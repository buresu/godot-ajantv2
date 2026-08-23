extends Control

var _aja
var _input: AJAInput
var _output: AJAOutput

var _preview_texture: ImageTexture
var _output_viewport: SubViewport
var _output_viewport_texture: Texture2D
var _output_primitive: Node3D
var _rotation_origin := Vector3.ZERO
var _rotation_start_usec := 0

var _device_select: OptionButton
var _input_source_select: OptionButton
var _input_channel_select: OptionButton
var _input_format_select: OptionButton
var _input_pixel_format_select: OptionButton
var _output_channel_select: OptionButton
var _output_destination_select: OptionButton
var _output_format_select: OptionButton
var _output_pixel_format_select: OptionButton
var _refresh_button: Button
var _input_button: Button
var _output_button: Button
var _status_label: Label
var _preview: TextureRect
var _device_info: TextEdit

const OUTPUT_ROTATION_SPEED := Vector3(0.45, 0.8, 0.2)

func _ready() -> void:
	_input = get_node_or_null("AJAInput")
	_output = get_node_or_null("AJAOutput")
	_output_viewport = get_node_or_null("OutputViewport")
	_output_primitive = get_node_or_null("OutputViewport/OutputScene/Primitive")
	if _output_primitive != null:
		_rotation_origin = _output_primitive.rotation
		_rotation_start_usec = Time.get_ticks_usec()
	if _output_viewport != null:
		_output_viewport_texture = _output_viewport.get_texture()
	_build_ui()
	if Engine.has_singleton("AJA"):
		_aja = Engine.get_singleton("AJA")
	_refresh_devices()

func _exit_tree() -> void:
	_stop_input()
	_stop_output()

func _process(_delta: float) -> void:
	if _output_primitive != null:
		var elapsed := float(Time.get_ticks_usec() - _rotation_start_usec) / 1_000_000.0
		var angle := _rotation_origin + OUTPUT_ROTATION_SPEED * elapsed
		_output_primitive.rotation = Vector3(
			fposmod(angle.x, TAU), fposmod(angle.y, TAU), fposmod(angle.z, TAU))

func _build_ui() -> void:
	var root := VBoxContainer.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.offset_left = 16
	root.offset_top = 16
	root.offset_right = -16
	root.offset_bottom = -16
	root.add_theme_constant_override("separation", 10)
	add_child(root)

	var top_row := HBoxContainer.new()
	top_row.add_theme_constant_override("separation", 8)
	root.add_child(top_row)

	_device_select = OptionButton.new()
	_device_select.custom_minimum_size = Vector2(320, 0)
	_device_select.item_selected.connect(_on_device_selected)
	top_row.add_child(_device_select)

	_refresh_button = Button.new()
	_refresh_button.text = "Refresh"
	_refresh_button.pressed.connect(_refresh_devices)
	top_row.add_child(_refresh_button)

	var output_config_row := HBoxContainer.new()
	output_config_row.add_theme_constant_override("separation", 8)
	root.add_child(output_config_row)

	var out_lbl := Label.new()
	out_lbl.text = "Out Ch:"
	output_config_row.add_child(out_lbl)
	_output_channel_select = OptionButton.new()
	_output_channel_select.custom_minimum_size = Vector2(120, 0)
	_output_channel_select.item_selected.connect(_on_output_channel_selected)
	output_config_row.add_child(_output_channel_select)

	var destination_lbl := Label.new()
	destination_lbl.text = "Destination:"
	output_config_row.add_child(destination_lbl)
	_output_destination_select = OptionButton.new()
	_output_destination_select.custom_minimum_size = Vector2(170, 0)
	_output_destination_select.item_selected.connect(_on_output_destination_selected)
	output_config_row.add_child(_output_destination_select)

	var fmt_lbl := Label.new()
	fmt_lbl.text = "Format:"
	output_config_row.add_child(fmt_lbl)
	_output_format_select = OptionButton.new()
	_output_format_select.custom_minimum_size = Vector2(240, 0)
	output_config_row.add_child(_output_format_select)

	var pixel_fmt_lbl := Label.new()
	pixel_fmt_lbl.text = "Pixel Format:"
	output_config_row.add_child(pixel_fmt_lbl)
	_output_pixel_format_select = OptionButton.new()
	_output_pixel_format_select.custom_minimum_size = Vector2(190, 0)
	output_config_row.add_child(_output_pixel_format_select)

	var input_config_row := HBoxContainer.new()
	input_config_row.add_theme_constant_override("separation", 8)
	root.add_child(input_config_row)

	var input_source_lbl := Label.new()
	input_source_lbl.text = "Input Source:"
	input_config_row.add_child(input_source_lbl)
	_input_source_select = OptionButton.new()
	_input_source_select.custom_minimum_size = Vector2(180, 0)
	_input_source_select.item_selected.connect(_on_input_source_selected)
	input_config_row.add_child(_input_source_select)

	var input_channel_lbl := Label.new()
	input_channel_lbl.text = "Capture Ch:"
	input_config_row.add_child(input_channel_lbl)
	_input_channel_select = OptionButton.new()
	_input_channel_select.custom_minimum_size = Vector2(160, 0)
	input_config_row.add_child(_input_channel_select)

	var input_format_lbl := Label.new()
	input_format_lbl.text = "Input Format:"
	input_config_row.add_child(input_format_lbl)
	_input_format_select = OptionButton.new()
	_input_format_select.custom_minimum_size = Vector2(260, 0)
	input_config_row.add_child(_input_format_select)

	var input_pixel_lbl := Label.new()
	input_pixel_lbl.text = "Input Pixel:"
	input_config_row.add_child(input_pixel_lbl)
	_input_pixel_format_select = OptionButton.new()
	_input_pixel_format_select.custom_minimum_size = Vector2(190, 0)
	input_config_row.add_child(_input_pixel_format_select)

	var action_row := HBoxContainer.new()
	action_row.add_theme_constant_override("separation", 8)
	root.add_child(action_row)

	_input_button = Button.new()
	_input_button.text = "Start Input"
	_input_button.pressed.connect(_toggle_input)
	action_row.add_child(_input_button)

	_output_button = Button.new()
	_output_button.text = "Start Output Scene"
	_output_button.pressed.connect(_toggle_output)
	action_row.add_child(_output_button)

	_status_label = Label.new()
	_status_label.text = "Ready"
	root.add_child(_status_label)

	var body := HSplitContainer.new()
	body.size_flags_vertical = Control.SIZE_EXPAND_FILL
	root.add_child(body)

	_preview = TextureRect.new()
	_preview.expand_mode = TextureRect.EXPAND_FIT_WIDTH_PROPORTIONAL
	_preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_preview.custom_minimum_size = Vector2(720, 405)
	body.add_child(_preview)

	_device_info = TextEdit.new()
	_device_info.editable = false
	_device_info.wrap_mode = TextEdit.LINE_WRAPPING_BOUNDARY
	_device_info.custom_minimum_size = Vector2(360, 0)
	body.add_child(_device_info)

func _refresh_devices() -> void:
	_stop_input()
	_stop_output()
	_preview.texture = null
	_preview_texture = null
	if _input != null:
		_input.set_texture(null)
	_device_select.clear()
	_device_info.text = ""

	if _aja == null:
		_set_controls_enabled(false)
		_status_label.text = "AJA extension is not loaded"
		return

	_aja.scan_devices()
	var devices: Array = _aja.get_devices()

	for device in devices:
		var index: int = device.index
		var label := "%d: %s" % [index, _device_label(device)]
		_device_select.add_item(label)
		_device_select.set_item_metadata(_device_select.item_count - 1, index)

	_set_controls_enabled(not devices.is_empty())

	if devices.is_empty():
		_status_label.text = "No AJA devices found"
		_input_source_select.clear()
		_input_channel_select.clear()
		_input_format_select.clear()
		_input_pixel_format_select.clear()
		_output_channel_select.clear()
		_output_destination_select.clear()
		_output_format_select.clear()
		_output_pixel_format_select.clear()
		return

	_device_select.select(0)
	_load_info_for_selected_device()
	_status_label.text = "Found %d AJA device(s)" % devices.size()

func _on_device_selected(_index: int) -> void:
	_stop_input()
	_stop_output()
	_load_info_for_selected_device()

func _load_info_for_selected_device() -> void:
	var device_index := _selected_device_index()
	if device_index < 0:
		return

	var device = _aja.get_device(device_index)
	if device == null:
		return

	_fill_input_source_select(device)
	_fill_input_channel_select(device)
	_fill_input_format_select(device.get_video_formats())
	_fill_input_pixel_format_select(device)
	_fill_channel_select(_output_channel_select, device.channel_count)
	_fill_output_destination_select(device)
	_fill_format_select(_output_format_select, device.get_video_formats())
	_fill_pixel_format_select(device)

	var lines: Array[String] = []
	lines.append("Device: %s" % device.name)
	lines.append("Model: %s" % device.model)
	lines.append("Video inputs: %d" % device.input_count)
	lines.append("Input sources: %d" % device.get_input_sources().size())
	lines.append("Video outputs: %d" % device.output_count)
	lines.append("FrameStore channels: %d" % device.channel_count)
	lines.append("Output destinations: %d" % device.get_output_destinations().size())
	lines.append("Can capture: %s" % str(device.capture_supported))
	lines.append("Can playback: %s" % str(device.playback_supported))
	lines.append("Video formats: %d" % _output_format_select.item_count)
	lines.append("Output pixel formats: %d" % max(0, _output_pixel_format_select.item_count - 1))
	_device_info.text = "\n".join(lines)

func _on_output_channel_selected(_index: int) -> void:
	if _output != null and _output.is_running():
		_stop_output()
	var device_index := _selected_device_index()
	if device_index < 0 or _aja == null:
		return
	var device = _aja.get_device(device_index)
	if device != null:
		_fill_pixel_format_select(device)

func _on_input_source_selected(_index: int) -> void:
	if _input != null and _input.is_running():
		_stop_input()
	var device_index := _selected_device_index()
	if device_index < 0 or _aja == null:
		return
	var device = _aja.get_device(device_index)
	if device != null:
		_fill_input_pixel_format_select(device)

func _on_output_destination_selected(_index: int) -> void:
	if _output != null and _output.is_running():
		_stop_output()
	var device_index := _selected_device_index()
	if device_index < 0 or _aja == null:
		return
	var device = _aja.get_device(device_index)
	if device != null:
		_fill_pixel_format_select(device)

func _fill_channel_select(select: OptionButton, count: int) -> void:
	select.clear()
	select.add_item("Auto (match destination)")
	select.set_item_metadata(0, AJAManager.AUTO)
	for i in count:
		select.add_item("Ch %d" % (i + 1))
		select.set_item_metadata(select.item_count - 1, i)
	select.disabled = (count == 0)
	select.select(0)

func _fill_format_select(select: OptionButton, formats: Array) -> void:
	select.clear()
	var preferred_index := -1
	var preferred_score := -INF
	for fmt in formats:
		var name: String = str(fmt.get("name", ""))
		var w: int = int(fmt.get("width", 0))
		var h: int = int(fmt.get("height", 0))
		var prog: bool = bool(fmt.get("progressive", true))
		var fps: float = float(fmt.get("frame_rate", 0.0))
		var label := "%s  %dx%d  %s  %.2f fps" % [
			name, w, h, "p" if prog else "i", fps]
		select.add_item(label)
		select.set_item_metadata(select.item_count - 1, fmt)

		# Prefer a progressive format near 60 fps. Rates above 60 fps are avoided
		# because the demo renderer would otherwise repeat frames.
		var score := minf(fps, 60.0)
		if fps >= 50.0 and fps <= 60.1:
			score += 1000.0
		elif fps > 60.1:
			score -= 100.0
		if prog:
			score += 100.0
		if w == 1920 and h == 1080:
			score += 10.0
		if score > preferred_score:
			preferred_score = score
			preferred_index = select.item_count - 1
	select.disabled = formats.is_empty()
	if preferred_index >= 0:
		select.select(preferred_index)

func _fill_output_destination_select(device) -> void:
	_output_destination_select.clear()
	_output_destination_select.add_item("Auto (from channel)")
	_output_destination_select.set_item_metadata(
		0, AJAManager.AUTO)
	for destination in device.get_output_destinations():
		var type: String = str(destination.get("type", ""))
		var name: String = str(destination.get("name", ""))
		var label := "%s %s" % [type, name] if not name.begins_with(type) else name
		_output_destination_select.add_item(label.strip_edges())
		_output_destination_select.set_item_metadata(
			_output_destination_select.item_count - 1,
			int(destination.get("id", AJAManager.AUTO)))
	_output_destination_select.select(0)

func _fill_input_source_select(device) -> void:
	_input_source_select.clear()
	_input_source_select.add_item("Auto (detect signal)")
	_input_source_select.set_item_metadata(0, AJAManager.AUTO)
	for source in device.get_input_sources():
		var type: String = str(source.get("type", ""))
		var name: String = str(source.get("name", ""))
		var label := "%s %s" % [type, name] if not name.begins_with(type) else name
		_input_source_select.add_item(label.strip_edges())
		_input_source_select.set_item_metadata(
			_input_source_select.item_count - 1,
			int(source.get("id", AJAManager.AUTO)))
	_input_source_select.select(0)

func _fill_input_channel_select(device) -> void:
	_input_channel_select.clear()
	_input_channel_select.add_item("Auto (match input)")
	_input_channel_select.set_item_metadata(0, AJAManager.AUTO)
	for i in device.channel_count:
		_input_channel_select.add_item("Channel %d" % (i + 1))
		_input_channel_select.set_item_metadata(
			_input_channel_select.item_count - 1, i)
	_input_channel_select.select(0)

func _fill_input_format_select(formats: Array) -> void:
	_input_format_select.clear()
	_input_format_select.add_item("Auto (detect signal)")
	_input_format_select.set_item_metadata(0, AJAManager.AUTO)
	for fmt in formats:
		var name: String = str(fmt.get("name", ""))
		var w: int = int(fmt.get("width", 0))
		var h: int = int(fmt.get("height", 0))
		var fps: float = float(fmt.get("frame_rate", 0.0))
		_input_format_select.add_item("%s  %dx%d  %.2f fps" % [name, w, h, fps])
		_input_format_select.set_item_metadata(
			_input_format_select.item_count - 1, int(fmt.get("id", 0)))
	_input_format_select.select(0)

func _fill_input_pixel_format_select(device) -> void:
	_input_pixel_format_select.clear()
	_input_pixel_format_select.add_item("Auto (match input)")
	_input_pixel_format_select.set_item_metadata(0, AJAManager.AUTO)
	var source := _selected_format(_input_source_select)
	for pixel_format in device.get_pixel_formats():
		var id := int(pixel_format.get("id", AJAManager.AUTO))
		if not device.supports_input_pixel_format(source, id):
			continue
		_input_pixel_format_select.add_item(str(pixel_format.get("name", "")))
		_input_pixel_format_select.set_item_metadata(
			_input_pixel_format_select.item_count - 1, id)
	_input_pixel_format_select.select(0)

func _fill_pixel_format_select(device) -> void:
	_output_pixel_format_select.clear()
	_output_pixel_format_select.add_item("Auto (prefer YUV8)")
	_output_pixel_format_select.set_item_metadata(0, AJAManager.AUTO)
	var channel := _selected_output_channel(device)
	for pixel_format in device.get_pixel_formats():
		var id := int(pixel_format.get("id", AJAManager.AUTO))
		if not device.supports_output_pixel_format(channel, id):
			continue
		_output_pixel_format_select.add_item(str(pixel_format.get("name", "")))
		_output_pixel_format_select.set_item_metadata(
			_output_pixel_format_select.item_count - 1, id)
	_output_pixel_format_select.select(0)

func _toggle_input() -> void:
	if _input != null and _input.is_running():
		_stop_input()
		return
	if _output != null and _output.is_running():
		_stop_output()

	var device_index := _selected_device_index()
	var input_source := _selected_format(_input_source_select)
	var channel := _selected_channel(_input_channel_select)
	var video_format := _selected_format(_input_format_select)
	var pixel_format := _selected_format(_input_pixel_format_select)
	if device_index < 0:
		_status_label.text = "Select an input device"
		return

	if _input == null:
		_status_label.text = "AJAInput class is not available"
		return

	_preview_texture = ImageTexture.new()
	_preview.texture = _preview_texture
	_input.set_texture(_preview_texture)
	_input.device_index = device_index
	_input.source = input_source
	_input.channel = channel
	_input.video_format = video_format
	_input.pixel_format = pixel_format

	if _input.start():
		_input_button.text = "Stop Input"
		var frame_size := _input.get_frame_size()
		_status_label.text = "Input started: %s -> Ch %d (%dx%d, %s)" % [
			_selected_input_source_name(), _input.get_active_channel() + 1,
			frame_size.x, frame_size.y,
			_pixel_format_name(_input.get_active_pixel_format())]
	else:
		_preview.texture = null
		_preview_texture = null
		_input.set_texture(null)
		_status_label.text = "Input failed to open"

func _toggle_output() -> void:
	if _output != null and _output.is_running():
		_stop_output()
		return
	if _input != null and _input.is_running():
		_stop_input()

	var device_index := _selected_device_index()
	var channel := _selected_channel(_output_channel_select)
	var destination := _selected_format(_output_destination_select)
	var fmt := _selected_format(_output_format_select)
	var pixel_format := _selected_format(_output_pixel_format_select)
	if device_index < 0 or fmt == 0:
		_status_label.text = "Select an output device and format"
		return

	if _output == null:
		_status_label.text = "AJAOutput class is not available"
		return

	_output.device_index = device_index
	_output.channel = channel
	_output.destination = destination
	_output.video_format = fmt
	_output.pixel_format = pixel_format
	var requested_size := _selected_video_format_size()
	if _output_viewport != null and requested_size.x > 0 and requested_size.y > 0:
		_output_viewport.size = requested_size

	if _output.start():
		var output_size := _output.get_frame_size()
		if _output_viewport != null and output_size.x > 0 and output_size.y > 0:
			_output_viewport.size = output_size
			_output_viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
			_output_viewport_texture = _output_viewport.get_texture()
		_preview.texture = _output_viewport_texture
		_output_button.text = "Stop Output Scene"
		_status_label.text = "Output scene started on %s (%dx%d, %s)" % [
			_selected_output_destination_name(), output_size.x, output_size.y,
			_pixel_format_name(_output.get_active_pixel_format())]
	else:
		_status_label.text = "Output failed to open"

func _stop_input() -> void:
	if _input != null:
		_input.stop()
		_input.set_texture(null)
	if _input_button != null:
		_input_button.text = "Start Input"

func _stop_output() -> void:
	if _output != null:
		_output.stop()
	if _output_button != null:
		_output_button.text = "Start Output Scene"

func _set_controls_enabled(enabled: bool) -> void:
	_device_select.disabled = not enabled
	_input_button.disabled = not enabled
	_output_button.disabled = not enabled

func _selected_device_index() -> int:
	var sel := _device_select.selected
	if sel < 0:
		return -1
	return int(_device_select.get_item_metadata(sel))

func _selected_channel(select: OptionButton) -> int:
	var sel := select.selected
	if sel < 0:
		return 0
	return int(select.get_item_metadata(sel))

func _selected_format(select: OptionButton) -> int:
	var sel := select.selected
	if sel < 0:
		return 0
	var metadata = select.get_item_metadata(sel)
	if metadata is Dictionary:
		return int(metadata.get("id", 0))
	return int(metadata)

func _selected_video_format_size() -> Vector2i:
	var sel := _output_format_select.selected
	if sel < 0:
		return Vector2i.ZERO
	var metadata = _output_format_select.get_item_metadata(sel)
	if metadata is Dictionary:
		return Vector2i(int(metadata.get("width", 0)), int(metadata.get("height", 0)))
	return Vector2i.ZERO

func _selected_output_channel(device) -> int:
	var destination := _selected_format(_output_destination_select)
	if destination != AJAManager.AUTO:
		for item in device.get_output_destinations():
			if int(item.get("id", AJAManager.AUTO)) == destination:
				return int(item.get("channel", 0))
	var channel := _selected_channel(_output_channel_select)
	return channel if channel != AJAManager.AUTO else 0

func _selected_output_destination_name() -> String:
	var sel := _output_destination_select.selected
	if sel < 0:
		return "Auto"
	if _selected_format(_output_destination_select) == AJAManager.AUTO:
		var channel := _selected_channel(_output_channel_select)
		return "Auto" if channel == AJAManager.AUTO else "Ch %d (Auto)" % (channel + 1)
	return _output_destination_select.get_item_text(sel)

func _selected_input_source_name() -> String:
	var sel := _input_source_select.selected
	if sel < 0:
		return "Auto"
	return _input_source_select.get_item_text(sel)

func _device_label(device) -> String:
	return device.name if not device.name.is_empty() else device.model

func _pixel_format_name(pixel_format: int) -> String:
	match pixel_format:
		AJAManager.PIXEL_FORMAT_8BIT_YCBCR:
			return "8-bit YCbCr (UYVY)"
		AJAManager.PIXEL_FORMAT_ABGR:
			return "ABGR"
		AJAManager.PIXEL_FORMAT_10BIT_YCBCR:
			return "10-bit YCbCr (v210)"
		AJAManager.PIXEL_FORMAT_10BIT_RGB:
			return "10-bit RGB"
		_:
			return "Unknown"
