# godot-ajantv2

Godot 4 GDExtension for AJA NTV2 video capture and output.

## API overview

The extension registers one singleton and three Godot classes:

- `AJA`: device discovery and shared constants (`AJAManager`)
- `AJADevice`: read-only device capabilities
- `AJAInput`: SDI/HDMI capture node
- `AJAOutput`: SDI/HDMI output node

Use `AJAManager.AUTO` for every automatic selection. Connector selection and
FrameStore channel selection are independent: `source`/`destination` selects
the physical connector, while `channel` selects the FrameStore used for DMA.
Leaving `channel` on Auto uses the channel associated with the connector.

## Devices

```gdscript
AJA.scan_devices()

for device: AJADevice in AJA.devices:
	print(device.index, ": ", device.name, " (", device.model, ")")
	print("capture=", device.capture_supported,
		" playback=", device.playback_supported)

var device: AJADevice = AJA.get_device(0)
var formats: Array = device.get_video_formats()
var pixels: Array = device.get_pixel_formats()
var inputs: Array = device.get_input_sources()
var outputs: Array = device.get_output_destinations()
```

`AJADevice` exposes these read-only properties:

`index`, `name`, `model`, `input_count`, `output_count`, `channel_count`,
`capture_supported`, and `playback_supported`.

Pixel-format compatibility can be queried with
`supports_input_pixel_format(source, pixel_format)` and
`supports_output_pixel_format(channel, pixel_format)`.

## Input

`AJAInput` inspector properties are `enabled`, `device_index`, `source`,
`channel`, `video_format`, `pixel_format`, and `texture`.

```gdscript
var input := AJAInput.new()
add_child(input)

input.device_index = 0
input.source = AJAManager.AUTO
input.channel = AJAManager.AUTO
input.video_format = AJAManager.AUTO
input.pixel_format = AJAManager.AUTO
input.texture = ImageTexture.new()

if input.start():
	print(input.get_frame_size())
	print(input.get_active_source())
	print(input.get_active_channel())
	print(input.get_active_video_format())
	print(input.get_active_pixel_format())
```

Auto input scans supported SDI and HDMI connectors for a valid signal. Auto
video format follows the detected wire format. Auto pixel format follows the
native input color space and converts captured frames to Godot RGBA8.

Use `has_frame()` to check whether a frame has arrived, `is_running()` to check
the capture state, and `stop()` to release the device.

First-generation HDMI devices such as KONA LHi internally convert RGB HDMI
input to YCbCr. The input path detects this hardware and uses its valid YUV8
crosspoint automatically. RGB10 capture on newer hardware is unpacked to
RGBA8, and RGB capture alpha is normalized to opaque for Godot compositing.

## Output

`AJAOutput` inspector properties are `enabled`, `device_index`, `destination`,
`channel`, `video_format`, `pixel_format`, and `texture`.

```gdscript
var output := AJAOutput.new()
add_child(output)

output.device_index = 0
output.destination = AJAManager.AUTO
output.channel = AJAManager.AUTO
output.video_format = format_id
output.pixel_format = AJAManager.AUTO
output.texture = viewport.get_texture()

if output.start():
	print(output.get_frame_size())
	print(output.get_active_destination())
	print(output.get_active_channel())
```

Output supports 8-bit YCbCr (UYVY), 10-bit YCbCr (v210), and ABGR where the
selected device and channel support them. Auto pixel format prefers YUV8 to
reduce host DMA bandwidth. The output resolution is derived from
`video_format` and is available through `get_frame_size()`.

Use `is_running()` to check the output state and `stop()` to release the
device.

The output path uses asynchronous GPU readback when available, keeps only the
newest rendered frame, and runs color conversion separately from the AJA
transfer thread. Two page-aligned DMA buffers and AutoCirculate preroll keep
the card clock fed without building a latency-producing frame queue.
