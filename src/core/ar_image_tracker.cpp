#include "ar_image_tracker.h"
#include <godot_cpp/core/class_db.hpp>

namespace godot {

void ARImageTracker::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_image_id"), &ARImageTracker::get_image_id);
	ClassDB::bind_method(D_METHOD("get_target_name"), &ARImageTracker::get_target_name);
	ClassDB::bind_method(D_METHOD("get_session_generation"), &ARImageTracker::get_session_generation);
	ClassDB::bind_method(D_METHOD("get_extents"), &ARImageTracker::get_extents);
	ClassDB::bind_method(D_METHOD("get_tracking_state"), &ARImageTracker::get_tracking_state);
	ClassDB::bind_method(D_METHOD("get_tracking_method"), &ARImageTracker::get_tracking_method);
	ClassDB::bind_method(D_METHOD("get_transform"), &ARImageTracker::get_transform);
	ClassDB::bind_method(D_METHOD("_notify_state"), &ARImageTracker::notify_state);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "image_id"), "", "get_image_id");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "target_name"), "", "get_target_name");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "session_generation"), "", "get_session_generation");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "extents"), "", "get_extents");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "tracking_state"), "", "get_tracking_state");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "tracking_method"), "", "get_tracking_method");
	ADD_PROPERTY(PropertyInfo(Variant::TRANSFORM3D, "transform"), "", "get_transform");
	ADD_SIGNAL(MethodInfo("tracking_state_changed", PropertyInfo(Variant::INT, "state")));
	BIND_ENUM_CONSTANT(TRACKING);
	BIND_ENUM_CONSTANT(PAUSED);
	BIND_ENUM_CONSTANT(STOPPED);
	BIND_ENUM_CONSTANT(NOT_TRACKING);
	BIND_ENUM_CONSTANT(FULL_TRACKING);
	BIND_ENUM_CONSTANT(LAST_KNOWN_POSE);
}

ARImageTracker::ARImageTracker() {
	set_tracker_type(XRServer::TRACKER_ANCHOR);
	set_tracker_desc("PocketAR image");
}

void ARImageTracker::notify_state() {
	notification_pending = false;
	emit_signal("tracking_state_changed", snapshot.tracking_state);
}

void ARImageTracker::update(const ARImageSnapshot &p_snapshot) {
	if (snapshot.tracking_state == STOPPED) return;
	const bool changed_state = snapshot.tracking_state != p_snapshot.tracking_state;
	const bool moved = p_snapshot.tracking_state == TRACKING && snapshot.transform != p_snapshot.transform;
	const bool renamed = snapshot.image_id != p_snapshot.image_id || snapshot.session_generation != p_snapshot.session_generation;
	snapshot = p_snapshot;
	if (renamed) set_tracker_name("pocketar/image/" + String::num_int64(snapshot.session_generation) + "/" + String::num_int64(snapshot.image_id));
	if (snapshot.tracking_state == TRACKING) {
		if (changed_state || moved || renamed) set_pose("default", snapshot.transform, Vector3(), Vector3(), XRPose::XR_TRACKING_CONFIDENCE_HIGH);
	} else if (changed_state || moved || renamed) {
		invalidate_pose("default");
	}
	if (changed_state && !notification_pending) {
		notification_pending = true;
		call_deferred("_notify_state");
	}
}

}
