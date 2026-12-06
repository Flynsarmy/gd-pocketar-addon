#include "ar_image_registry.h"
#include <godot_cpp/classes/xr_server.hpp>

namespace godot {

void ARImageRegistry::changed() {
	if (owner) owner->call_deferred("emit_signal", "images_changed");
}

Ref<ARImageTracker> ARImageRegistry::ensure(int64_t p_id, const String &p_name, int64_t p_generation) {
	const auto found = trackers.find(p_id);
	if (found != trackers.end()) return found->second;
	ARImageSnapshot snapshot;
	snapshot.image_id = p_id;
	snapshot.target_name = p_name;
	snapshot.session_generation = p_generation;
	snapshot.tracking_state = ARImageTracker::PAUSED;
	Ref<ARImageTracker> image;
	image.instantiate();
	image->update(snapshot);
	trackers.emplace(p_id, image);
	XRServer::get_singleton()->add_tracker(image);
	changed();
	return image;
}

bool ARImageRegistry::owns(const Ref<ARImageTracker> &p_image) const {
	if (p_image.is_null()) return false;
	const auto found = trackers.find(p_image->get_image_id());
	return found != trackers.end() && found->second == p_image;
}

void ARImageRegistry::update(const ARImageSnapshot &p_snapshot) {
	const auto found = trackers.find(p_snapshot.image_id);
	if (found == trackers.end()) return;
	found->second->update(p_snapshot);
}

void ARImageRegistry::remove(int64_t p_id) {
	const auto found = trackers.find(p_id);
	if (found == trackers.end()) return;
	const Ref<ARImageTracker> image = found->second;
	trackers.erase(found);
	ARImageSnapshot stopped = image->get_snapshot();
	stopped.tracking_state = ARImageTracker::STOPPED;
	stopped.tracking_method = ARImageTracker::NOT_TRACKING;
	image->update(stopped);
	XRServer::get_singleton()->remove_tracker(image);
	changed();
}

void ARImageRegistry::clear() {
	if (trackers.empty()) return;
	const auto previous = std::move(trackers);
	trackers.clear();
	for (const auto &entry : previous) {
		ARImageSnapshot stopped = entry.second->get_snapshot();
		stopped.tracking_state = ARImageTracker::STOPPED;
		stopped.tracking_method = ARImageTracker::NOT_TRACKING;
		entry.second->update(stopped);
		XRServer::get_singleton()->remove_tracker(entry.second);
	}
	changed();
}

void ARImageRegistry::pause() {
	for (const auto &entry : trackers) {
		ARImageSnapshot paused = entry.second->get_snapshot();
		if (paused.tracking_state == ARImageTracker::STOPPED) continue;
		paused.tracking_state = ARImageTracker::PAUSED;
		paused.tracking_method = ARImageTracker::NOT_TRACKING;
		entry.second->update(paused);
	}
}

}
