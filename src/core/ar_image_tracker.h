#pragma once

#include <godot_cpp/classes/xr_positional_tracker.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace godot {

struct ARImageSnapshot {
	int64_t image_id = 0;
	String target_name;
	int64_t session_generation = 0;
	Transform3D transform;
	Vector2 extents;
	int tracking_state = 1;
	int tracking_method = 0;

	bool operator==(const ARImageSnapshot &p_other) const {
		return image_id == p_other.image_id && target_name == p_other.target_name && session_generation == p_other.session_generation &&
			transform == p_other.transform && extents == p_other.extents && tracking_state == p_other.tracking_state &&
			tracking_method == p_other.tracking_method;
	}
	bool operator!=(const ARImageSnapshot &p_other) const { return !(*this == p_other); }
};

class ARImageRegistry;

class ARImageTracker : public XRPositionalTracker {
	GDCLASS(ARImageTracker, XRPositionalTracker)
	friend class ARImageRegistry;

public:
	enum TrackingState { TRACKING, PAUSED, STOPPED };
	enum TrackingMethod { NOT_TRACKING, FULL_TRACKING, LAST_KNOWN_POSE };

private:
	ARImageSnapshot snapshot;
	bool notification_pending = false;
	void notify_state();

protected:
	static void _bind_methods();

public:
	ARImageTracker();
	void update(const ARImageSnapshot &p_snapshot);
	const ARImageSnapshot &get_snapshot() const { return snapshot; }
	int64_t get_image_id() const { return snapshot.image_id; }
	String get_target_name() const { return snapshot.target_name; }
	int64_t get_session_generation() const { return snapshot.session_generation; }
	Vector2 get_extents() const { return snapshot.extents; }
	int get_tracking_state() const { return snapshot.tracking_state; }
	int get_tracking_method() const { return snapshot.tracking_method; }
	Transform3D get_transform() const { return snapshot.transform; }
};

}
VARIANT_ENUM_CAST(godot::ARImageTracker::TrackingState)
VARIANT_ENUM_CAST(godot::ARImageTracker::TrackingMethod)
