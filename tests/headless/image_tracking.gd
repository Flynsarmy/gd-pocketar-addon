extends SceneTree

const AR_VIEW: PackedScene = preload("res://addons/pocketar/ar_view.tscn")

var failures: int = 0


func _initialize() -> void:
	_run.call_deferred()


func _check(condition: bool, message: String) -> void:
	if not condition:
		failures += 1
		printerr("IMAGE FAIL " + message)


func _texture(width: int, height: int) -> ImageTexture:
	var image := Image.create(width, height, false, Image.FORMAT_RGBA8)
	for y: int in range(height):
		for x: int in range(width):
			image.set_pixel(x, y, Color.BLACK if (x / 8 + y / 8) % 2 == 0 else Color.WHITE)
	return ImageTexture.create_from_image(image)


func packet_camera_origin(p_view: ARView) -> Vector3:
	return p_view.applied_packet.camera_transform.origin


func _run() -> void:
	var target := ARImageTarget.new()
	target.target_name = "marker-a"
	target.physical_width = 0.2
	target.texture = _texture(100, 50)
	var second := ARImageTarget.new()
	second.target_name = "marker-b"
	second.physical_width = 0.1
	second.texture = _texture(80, 80)

	var view: ARView = AR_VIEW.instantiate() as ARView
	view.backend = ARView.Backend.SYNTHETIC
	view.image_targets = [target, second]
	root.add_child(view)
	view.set_anchors_and_offsets_preset(Control.PRESET_TOP_LEFT)
	view.size = Vector2(640, 480)
	view.call("_update_geometry")
	await process_frame
	await process_frame

	var trackers: Array[ARImageTracker] = view.get_image_trackers()
	_check(trackers.size() == 2, "synthetic publishes every configured marker")
	var first: ARImageTracker = view.find_image_tracker("marker-a")
	var second_tracker: ARImageTracker = view.find_image_tracker("marker-b")
	_check(first != null and second_tracker != null, "trackers are found by target name")
	_check(first.get_tracker_type() == XRServer.TRACKER_ANCHOR, "image tracker category")
	_check(first.get_tracker_name() == "pocketar/image/%d/1" % first.session_generation, "image tracker name")
	_check(first.extents.is_equal_approx(Vector2(0.2, 0.1)), "marker extents include aspect height")
	_check(first.tracking_state == ARImageTracker.TRACKING, "synthetic marker tracks")
	_check(first.tracking_method == ARImageTracker.FULL_TRACKING, "synthetic marker is fully tracked")
	_check(first.transform.basis.z.dot(packet_camera_origin(view) - first.transform.origin) > 0.0, "marker +Z faces the camera")

	var packet: ARFramePacket = view.applied_packet
	_check(packet != null and packet.images.size() == 2, "packet copies marker values")
	_check(packet.images[0]["target_name"] == "marker-a", "packet marker name")
	_check((packet.images[0]["extents"] as Vector2).is_equal_approx(Vector2(0.2, 0.1)), "packet marker extents")
	var copied: Array[Dictionary] = packet.images
	copied.clear()
	_check(packet.images.size() == 2, "packet marker array is a copy")

	var node: XRAnchor3D = view.add_image_node(first)
	_check(node != null and node.get_parent() == view.scene_root.get_parent(), "image node follows under XROrigin3D")
	_check(node != null and node.tracker == first.get_tracker_name(), "image node uses the tracker name")
	_check(node != null and node.show_when_tracked, "image node follows tracking visibility")

	var changes: Array[int] = []
	first.tracking_state_changed.connect(func(state: int) -> void: changes.append(state))
	view.set("suspended", true)
	_check(first.tracking_state == ARImageTracker.PAUSED, "suspension pauses markers synchronously")
	_check(not first.get_pose("default").has_tracking_data, "paused marker pose is invalid")
	await process_frame
	_check(changes.has(ARImageTracker.PAUSED), "marker state changes notify")
	view.set("suspended", false)
	await process_frame
	await process_frame
	_check(first.tracking_state == ARImageTracker.TRACKING, "resume recovers the same marker")

	var previous_generation: int = view.session_generation
	view.reset()
	_check(view.session_generation > previous_generation, "reset changes generation")
	_check(first.tracking_state == ARImageTracker.STOPPED, "reset stops old markers")
	await process_frame
	await process_frame
	var replacement: ARImageTracker = view.find_image_tracker("marker-a")
	_check(replacement != null and replacement != first, "reset publishes replacement marker trackers")
	_check(replacement.session_generation == view.session_generation, "replacement belongs to the new generation")

	var membership: Array[bool] = []
	view.images_changed.connect(func() -> void: membership.append(true))
	view.image_targets = []
	for _frame: int in range(20):
		await process_frame
		if view.applied_packet != null and view.applied_packet.images.is_empty():
			break
	_check(not membership.is_empty(), "membership changes notify") 
	_check(view.get_image_trackers().is_empty(), "clearing targets removes marker trackers")
	_check(view.applied_packet.images.is_empty(), "clearing targets empties packet markers")

	view.free()
	print("IMAGE RESULT " + ("PASS" if failures == 0 else "FAIL"))
	quit(0 if failures == 0 else 1)
