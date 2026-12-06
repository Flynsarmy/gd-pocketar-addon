#pragma once

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/array.hpp>
#include <vector>

namespace godot {

// A reference image for image tracking. The printed width must match physical_width.
class ARImageTarget : public Resource {
	GDCLASS(ARImageTarget, Resource)

	String target_name;
	Ref<Texture2D> texture;
	float physical_width = 0.2f;

protected:
	static void _bind_methods();

public:
	ARImageTarget();
	String get_target_name() const { return target_name; }
	void set_target_name(const String &p_name) { target_name = p_name; }
	Ref<Texture2D> get_texture() const { return texture; }
	void set_texture(const Ref<Texture2D> &p_texture) { texture = p_texture; }
	float get_physical_width() const { return physical_width; }
	void set_physical_width(float p_width);
};

struct ARImageTargetData {
	String target_name;
	Ref<Image> image;
	float physical_width = 0;
};

// Reads configured resources into owned pixel copies, reporting invalid targets without aborting the set.
bool read_image_targets(const Array &p_targets, std::vector<ARImageTargetData> &r_targets, Array &r_errors);

}
