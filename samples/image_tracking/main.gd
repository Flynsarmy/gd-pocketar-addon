extends Control

const AR_VIEW: PackedScene = preload("res://addons/pocketar/ar_view.tscn")
const STATE_NAMES: Array[String] = ["unsupported", "checking", "needs-install", "installing", "permission-denied", "ready", "initializing", "tracking", "paused", "failed"]

const MARKERS: Array[Dictionary] = [
	{
		"name": "sun",
		"texture": preload("res://markers/pocketar-sun.png"),
		"physical_width": 0.15,
		"color": Color(1.0, 0.55, 0.12),
	},
	{
		"name": "moon",
		"texture": preload("res://markers/pocketar-moon.png"),
		"physical_width": 0.15,
		"color": Color(0.22, 0.62, 1.0),
	},
]

var ar: ARView
var marker_nodes: Dictionary = {}
var animation_time: float = 0.0

@onready var panel: PanelContainer = $HUD
@onready var marker_panel: PanelContainer = $MarkerPanel
@onready var status: Label = $HUD/Controls/Status
@onready var start_button: Button = $HUD/Controls/Buttons/Start
@onready var reset_button: Button = $HUD/Controls/Buttons/Reset
@onready var markers_button: CheckButton = $HUD/Controls/Buttons/Markers
@onready var marker_row: HBoxContainer = $MarkerPanel/Controls/Markers


func _ready() -> void:
	start_button.pressed.connect(_start)
	reset_button.pressed.connect(_reset)
	markers_button.toggled.connect(_set_marker_panel_visible)
	_build_marker_previews()
	_update_status()


func _build_marker_previews() -> void:
	for marker: Dictionary in MARKERS:
		var column := VBoxContainer.new()
		column.add_theme_constant_override("separation", 4)
		var preview := TextureRect.new()
		preview.texture = marker["texture"]
		preview.custom_minimum_size = Vector2(84, 84)
		preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		var label := Label.new()
		label.text = String(marker["name"])
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.add_theme_font_size_override("font_size", 15)
		column.add_child(preview)
		column.add_child(label)
		marker_row.add_child(column)


func _start() -> void:
	if ar != null:
		if Engine.has_singleton("PocketARPlugin"):
			Engine.get_singleton("PocketARPlugin").requestSession()
		return
	var targets: Array[ARImageTarget] = []
	for marker: Dictionary in MARKERS:
		var target := ARImageTarget.new()
		target.target_name = String(marker["name"])
		target.texture = marker["texture"]
		target.physical_width = float(marker["physical_width"])
		targets.append(target)
	ar = AR_VIEW.instantiate() as ARView
	ar.image_targets = targets
	match OS.get_name():
		"iOS": ar.backend = ARView.Backend.ARKIT
		"Android": ar.backend = ARView.Backend.ARCORE
		_: ar.backend = ARView.Backend.SYNTHETIC
	ar.composition = ARView.Composition.IN_SCENE
	ar.images_changed.connect(_markers_changed)
	ar.session_generation_changed.connect(_clear_markers)
	ar.session_state_changed.connect(_update_status)
	ar.tracking_reason_changed.connect(_update_status)
	add_child(ar)
	ar.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	panel.reparent(ar.hud)
	marker_panel.reparent(ar.hud)
	reset_button.disabled = false
	markers_button.disabled = false
	_refresh_markers.call_deferred()
	_update_status()


func _set_marker_panel_visible(visible_now: bool) -> void:
	marker_panel.visible = visible_now


func _markers_changed() -> void:
	_refresh_markers()
	_update_status()


func _refresh_markers() -> void:
	if ar == null:
		return
	var current: Dictionary = {}
	for image: ARImageTracker in ar.get_image_trackers():
		var key := String(image.get_tracker_name())
		current[key] = true
		if marker_nodes.has(key):
			continue
		var node := ar.add_image_node(image)
		if node == null:
			continue
		marker_nodes[key] = node
		node.set_meta("phase", float(marker_nodes.size()) * 1.7)
		node.set_meta("spin", 0.7 if image.target_name == "sun" else -0.9)
		node.add_child(_make_marker_content(image.target_name, image.extents))
	for key: String in marker_nodes.keys():
		if not current.has(key):
			var node: XRAnchor3D = marker_nodes[key]
			marker_nodes.erase(key)
			if is_instance_valid(node):
				node.queue_free()


func _clear_markers(_generation: int) -> void:
	for node: XRAnchor3D in marker_nodes.values():
		if is_instance_valid(node):
			node.queue_free()
	marker_nodes.clear()
	_refresh_markers.call_deferred()
	_update_status()


func _make_marker_content(target_name: String, extents: Vector2) -> Node3D:
	var marker: Dictionary = _marker_by_name(target_name)
	var color: Color = marker.get("color", Color.WHITE)
	var content := Node3D.new()
	content.name = "Content"
	# Marker-local +Z points out of the printed surface, toward the viewer.
	if ar != null and ar.backend == ARView.Backend.SYNTHETIC:
		var card := MeshInstance3D.new()
		var quad := QuadMesh.new()
		quad.size = extents
		card.mesh = quad
		var card_material := StandardMaterial3D.new()
		card_material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		card_material.albedo_texture = marker["texture"]
		card_material.cull_mode = BaseMaterial3D.CULL_DISABLED
		card.material_override = card_material
		card.position.z = 0.001
		content.add_child(card)
	var base := MeshInstance3D.new()
	var disc := CylinderMesh.new()
	disc.top_radius = minf(extents.x, extents.y) * 0.42
	disc.bottom_radius = disc.top_radius
	disc.height = 0.006
	disc.radial_segments = 32
	disc.rings = 1
	base.mesh = disc
	base.rotation_degrees.x = 90.0
	base.position.z = 0.003
	base.material_override = _marker_material(color.darkened(0.55), false)
	content.add_child(base)
	var floater := Node3D.new()
	floater.name = "Floater"
	floater.position.z = 0.085
	content.add_child(floater)
	if target_name == "moon":
		for index: int in range(3):
			var slab := MeshInstance3D.new()
			var box := BoxMesh.new()
			box.size = Vector3(0.07, 0.07, 0.014)
			slab.mesh = box
			slab.position.z = float(index - 1) * 0.026
			slab.rotation.z = index * PI / 6.0
			slab.material_override = _marker_material(color, index == 1)
			floater.add_child(slab)
	else:
		var gem := MeshInstance3D.new()
		var sphere := SphereMesh.new()
		sphere.radius = 0.038
		sphere.height = 0.10
		sphere.radial_segments = 6
		sphere.rings = 3
		gem.mesh = sphere
		gem.rotation_degrees.x = 90.0
		gem.material_override = _marker_material(color, true)
		floater.add_child(gem)
		var halo := MeshInstance3D.new()
		var torus := TorusMesh.new()
		torus.inner_radius = 0.055
		torus.outer_radius = 0.065
		torus.rings = 18
		torus.ring_segments = 6
		halo.mesh = torus
		halo.rotation_degrees.x = 90.0
		halo.material_override = _marker_material(color.lightened(0.25), false)
		floater.add_child(halo)
	return content


func _marker_by_name(target_name: String) -> Dictionary:
	for marker: Dictionary in MARKERS:
		if String(marker["name"]) == target_name:
			return marker
	return {}


func _marker_material(color: Color, emissive: bool) -> StandardMaterial3D:
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = color
	if emissive:
		material.emission_enabled = true
		material.emission = color
		material.emission_energy_multiplier = 0.9
	return material


func _process(delta: float) -> void:
	animation_time += delta
	for node: XRAnchor3D in marker_nodes.values():
		if not is_instance_valid(node):
			continue
		var floater := node.get_node_or_null("Content/Floater") as Node3D
		if floater == null:
			continue
		var phase: float = float(node.get_meta("phase", 0.0))
		floater.rotation.z = animation_time * float(node.get_meta("spin", 1.0))
		floater.position.z = 0.085 + sin(animation_time * 2.2 + phase) * 0.008


func _update_status(_value: int = 0) -> void:
	if ar == null:
		status.text = "Press Start AR, then point the camera at a printed marker."
		start_button.text = "Start AR"
		start_button.visible = true
		return
	var state_name: String = STATE_NAMES[ar.session_state]
	var marker_count: int = ar.get_image_trackers().size()
	var message: String
	if ar.backend == ARView.Backend.SYNTHETIC:
		message = "Desktop preview: markers are shown in front of the synthetic camera."
	else:
		match ar.session_state:
			PocketAR.UNSUPPORTED: message = "This device does not support AR."
			PocketAR.CHECKING: message = "Checking AR support and camera permission."
			PocketAR.NEEDS_INSTALL: message = "AR services need installation or an update. Tap Retry setup."
			PocketAR.INSTALLING: message = "Finish installing Google Play Services for AR."
			PocketAR.PERMISSION_DENIED:
				message = "Camera permission denied. Allow Camera in app settings."
				if OS.get_name() == "Android": message += " Or tap Retry setup."
			PocketAR.PAUSED: message = "AR interrupted. Return to the app to resume."
			PocketAR.FAILED: message = "AR setup failed. Reset the session."
			PocketAR.TRACKING: message = "Point the camera at a printed marker."
			_: message = "Move the phone slowly to improve tracking."
	status.text = "Camera: %s\nTracking: %s / %s\nMarkers: %d\n%s" % [
		ARView.Backend.keys()[ar.backend], state_name,
		ClassDB.class_get_enum_constants("PocketAR", "TrackingReason")[ar.tracking_reason],
		marker_count, message]
	start_button.text = "Retry setup"
	start_button.visible = OS.get_name() == "Android" and ar.session_state in [
		PocketAR.NEEDS_INSTALL, PocketAR.PERMISSION_DENIED, PocketAR.FAILED]


func _reset() -> void:
	if ar != null:
		ar.reset()
