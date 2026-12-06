#include "ar_image_target.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <cmath>

namespace godot {

void ARImageTarget::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_target_name"), &ARImageTarget::get_target_name);
	ClassDB::bind_method(D_METHOD("set_target_name", "name"), &ARImageTarget::set_target_name);
	ClassDB::bind_method(D_METHOD("get_texture"), &ARImageTarget::get_texture);
	ClassDB::bind_method(D_METHOD("set_texture", "texture"), &ARImageTarget::set_texture);
	ClassDB::bind_method(D_METHOD("get_physical_width"), &ARImageTarget::get_physical_width);
	ClassDB::bind_method(D_METHOD("set_physical_width", "width"), &ARImageTarget::set_physical_width);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "target_name"), "set_target_name", "get_target_name");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "texture", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_texture", "get_texture");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "physical_width", PROPERTY_HINT_RANGE, "0.01,10,0.001,or_greater", PROPERTY_USAGE_DEFAULT), "set_physical_width", "get_physical_width");
}

ARImageTarget::ARImageTarget() {
	set_physical_width(0.2f);
}

void ARImageTarget::set_physical_width(float p_width) {
	if (!std::isfinite(p_width) || p_width <= 0) {
		ERR_PRINT("ARImageTarget.physical_width must be finite and positive.");
		return;
	}
	physical_width = p_width;
}

bool read_image_targets(const Array &p_targets, std::vector<ARImageTargetData> &r_targets, Array &r_errors) {
	r_targets.clear();
	r_errors.clear();
	for (int i = 0; i < p_targets.size(); ++i) {
		Ref<ARImageTarget> target = p_targets[i];
		if (target.is_null()) {
			const String error = String("Image target %d is not an ARImageTarget.") % int64_t(i);
			r_errors.push_back(error);
			WARN_PRINT(error);
			continue;
		}
		const Ref<Texture2D> texture = target->get_texture();
		if (texture.is_null()) {
			const String error = String("Image target %d has no texture.") % int64_t(i);
			r_errors.push_back(error);
			WARN_PRINT(error);
			continue;
		}
		Ref<Image> image = texture->get_image();
		if (image.is_null() || image->is_empty()) {
			const String error = String("Image target %d texture has no readable image.") % int64_t(i);
			r_errors.push_back(error);
			WARN_PRINT(error);
			continue;
		}
		ARImageTargetData data;
		data.target_name = target->get_target_name().strip_edges();
		if (data.target_name.is_empty()) data.target_name = String("image_%d") % int64_t(i + 1);
		data.image = image;
		data.physical_width = target->get_physical_width();
		r_targets.push_back(data);
	}
	return r_errors.is_empty();
}

}
