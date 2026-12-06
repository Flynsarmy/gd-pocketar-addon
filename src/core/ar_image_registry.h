#pragma once

#include "ar_image_tracker.h"
#include <map>

namespace godot {

class ARImageRegistry {
	Object *owner = nullptr;
	std::map<int64_t, Ref<ARImageTracker>> trackers;

	void changed();

public:
	void configure(Object *p_owner) { owner = p_owner; }
	Ref<ARImageTracker> ensure(int64_t p_id, const String &p_name, int64_t p_generation);
	bool owns(const Ref<ARImageTracker> &p_image) const;
	void update(const ARImageSnapshot &p_snapshot);
	void remove(int64_t p_id);
	void clear();
	void pause();
	bool empty() const { return trackers.empty(); }
	const std::map<int64_t, Ref<ARImageTracker>> &get_trackers() const { return trackers; }
};

}
