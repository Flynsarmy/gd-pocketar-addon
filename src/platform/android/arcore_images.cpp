#include "arcore_interface.h"
#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace godot {

static_assert(int(ARImageTracker::TRACKING) == int(AR_TRACKING_STATE_TRACKING) && int(ARImageTracker::PAUSED) == int(AR_TRACKING_STATE_PAUSED), "ARImageTracker tracking states are passed to ARCore unchanged");
static_assert(int(ARImageTracker::NOT_TRACKING) == int(AR_AUGMENTED_IMAGE_TRACKING_METHOD_NOT_TRACKING) &&
		int(ARImageTracker::FULL_TRACKING) == int(AR_AUGMENTED_IMAGE_TRACKING_METHOD_FULL_TRACKING) &&
		int(ARImageTracker::LAST_KNOWN_POSE) == int(AR_AUGMENTED_IMAGE_TRACKING_METHOD_LAST_KNOWN_POSE), "ARImageTracker tracking methods are passed to ARCore unchanged");

void ARCoreInterface::set_image_targets(const Array &p_targets) {
	ERR_FAIL_COND(initialized && !on_owner_thread());
	std::vector<ARImageTargetData> targets;
	Array errors;
	read_image_targets(p_targets, targets, errors);
	image_targets = std::move(targets);
	image_target_errors = errors;
	if (initialized) reset();
}

Array ARCoreInterface::get_image_trackers() const {
	Array result;
	for (const auto &entry : images.get_trackers()) result.push_back(entry.second);
	return result;
}

void ARCoreInterface::build_image_database() {
	image_database_errors.clear();
	image_database_targets.clear();
	diagnostics["image_target_count"] = int64_t(0);
	diagnostics["image_database_errors"] = image_database_errors;
	if (!session || !config || image_targets.empty()) return;
	ArAugmentedImageDatabase *database = nullptr;
	api.ArAugmentedImageDatabase_create(session, &database);
	if (!database) {
		const String error = "ARCore could not create an augmented image database.";
		image_database_errors.push_back(error);
		WARN_PRINT(error);
		return;
	}
	int32_t added = 0;
	for (size_t i = 0; i < image_targets.size(); ++i) {
		const ARImageTargetData &target = image_targets[i];
		Ref<Image> grayscale = target.image;
		if (grayscale->get_format() != Image::FORMAT_L8) {
			grayscale = grayscale->duplicate();
			grayscale->convert(Image::FORMAT_L8);
		}
		if (grayscale->is_empty() || grayscale->get_width() <= 0 || grayscale->get_height() <= 0) {
			const String error = String("Image target '%s' has no usable pixels.") % target.target_name;
			image_database_errors.push_back(error);
			WARN_PRINT(error);
			continue;
		}
		const PackedByteArray pixels = grayscale->get_data();
		const CharString name = target.target_name.utf8();
		int32_t index = -1;
		const ArStatus status = api.ArAugmentedImageDatabase_addImageWithPhysicalSize(session, database, name.get_data(),
			pixels.ptr(), grayscale->get_width(), grayscale->get_height(), grayscale->get_width(), target.physical_width, &index);
		if (status != AR_SUCCESS || index < 0) {
			const String error = "Image target '" + target.target_name + "' was rejected by ARCore, status=" + String::num_int64(status) + ".";
			image_database_errors.push_back(error);
			WARN_PRINT(error);
			continue;
		}
		image_database_targets[index] = i;
		++added;
	}
	if (added > 0) api.ArConfig_setAugmentedImageDatabase(session, config, database);
	api.ArAugmentedImageDatabase_destroy(database);
	diagnostics["image_target_count"] = int64_t(added);
	diagnostics["image_database_errors"] = image_database_errors;
}

void ARCoreInterface::refresh_images() {
	if (image_targets.empty()) return;
	api.ArFrame_getUpdatedTrackables(session, frame, AR_TRACKABLE_AUGMENTED_IMAGE, trackable_list);
	int32_t count = 0;
	api.ArTrackableList_getSize(session, trackable_list, &count);
	for (int i = 0; i < count; ++i) {
		ArTrackable *trackable = nullptr;
		api.ArTrackableList_acquireItem(session, trackable_list, i, &trackable);
		if (!trackable) continue;
		ArAugmentedImage *native = reinterpret_cast<ArAugmentedImage *>(trackable);
		ArTrackingState tracking;
		api.ArTrackable_getTrackingState(session, trackable, &tracking);
		const auto found = augmented_images.find(native);
		if (tracking == AR_TRACKING_STATE_STOPPED) {
			if (found != augmented_images.end()) {
				images.remove(found->second.id);
				augmented_images.erase(found);
				increment("tracked_image_stops");
			}
			api.ArTrackable_release(trackable);
			continue;
		}
		int32_t index = -1;
		api.ArAugmentedImage_getIndex(session, native, &index);
		const auto target_index = image_database_targets.find(index);
		if (target_index == image_database_targets.end()) {
			api.ArTrackable_release(trackable);
			continue;
		}
		ImageEntry entry;
		if (found != augmented_images.end()) {
			entry = found->second;
		} else {
			entry.id = int64_t(target_index->second) + 1;
			augmented_images.emplace(native, entry);
		}
		const String &name = image_targets[target_index->second].target_name;
		images.ensure(entry.id, name, generation);
		ARImageSnapshot snapshot;
		snapshot.image_id = entry.id;
		snapshot.target_name = name;
		snapshot.session_generation = generation;
		api.ArAugmentedImage_getCenterPose(session, native, scratch_pose);
		const Transform3D arcore_pose = read_pose();
		const Basis &basis = arcore_pose.basis;
		snapshot.transform = Transform3D(Basis(basis.get_column(0), -basis.get_column(2), basis.get_column(1)), arcore_pose.origin);
		float width = 0, height = 0;
		api.ArAugmentedImage_getExtentX(session, native, &width);
		api.ArAugmentedImage_getExtentZ(session, native, &height);
		snapshot.extents = Vector2(width, height);
		snapshot.tracking_state = tracking == AR_TRACKING_STATE_TRACKING ? ARImageTracker::TRACKING : ARImageTracker::PAUSED;
		ArAugmentedImageTrackingMethod method;
		api.ArAugmentedImage_getTrackingMethod(session, native, &method);
		snapshot.tracking_method = int(method);
		images.update(snapshot);
		if (snapshot.tracking_state == ARImageTracker::TRACKING) increment("tracked_image_updates");
		api.ArTrackable_release(trackable);
	}
}

void ARCoreInterface::copy_images(ARFramePacket &r_packet) {
	r_packet.images.clear();
	if (augmented_images.empty()) return;
	r_packet.images.reserve(augmented_images.size());
	for (const auto &entry : augmented_images) {
		const auto found = images.get_trackers().find(entry.second.id);
		if (found != images.get_trackers().end()) r_packet.images.push_back(found->second->get_snapshot());
	}
}

void ARCoreInterface::clear_images() {
	image_database_targets.clear();
	if (augmented_images.empty()) {
		images.clear();
		return;
	}
	for (const auto &entry : augmented_images) api.ArTrackable_release(reinterpret_cast<ArTrackable *>(entry.first));
	augmented_images.clear();
	images.clear();
}

}
