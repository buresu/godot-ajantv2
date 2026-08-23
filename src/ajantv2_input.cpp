#include "ajantv2_input.hpp"

#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/mutex_lock.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <libyuv.h>

#include <ajabase/system/process.h>
#include <ntv2signalrouter.h>

#include <cstring>
#include <vector>

#include "ajantv2.hpp"

using namespace godot;

namespace {

NTV2InputSource choose_input_source(CNTV2Card &card, int64_t requested_source,
                                    int legacy_channel) {
  NTV2InputSourceSet sources;
  NTV2DeviceGetSupportedInputSources(card.GetDeviceID(), sources,
                                     NTV2_IOKINDS_ALL);
  for (auto it = sources.begin(); it != sources.end();) {
    if (!NTV2_INPUT_SOURCE_IS_SDI(*it) && !NTV2_INPUT_SOURCE_IS_HDMI(*it)) {
      it = sources.erase(it);
    } else {
      ++it;
    }
  }

  if (requested_source != aja::INPUT_SOURCE_AUTO) {
    const NTV2InputSource requested = (NTV2InputSource)requested_source;
    return sources.find(requested) != sources.end()
               ? requested
               : NTV2_INPUTSOURCE_INVALID;
  }

  const NTV2InputSource preferred = NTV2ChannelToInputSource(
      aja::index_to_channel(legacy_channel), NTV2_IOKINDS_SDI);
  if (sources.find(preferred) != sources.end() &&
      NTV2_IS_VALID_VIDEO_FORMAT(card.GetInputVideoFormat(preferred))) {
    return preferred;
  }
  for (const NTV2InputSource source : sources) {
    if (NTV2_IS_VALID_VIDEO_FORMAT(card.GetInputVideoFormat(source))) {
      return source;
    }
  }
  if (sources.find(preferred) != sources.end()) {
    return preferred;
  }
  return sources.empty() ? NTV2_INPUTSOURCE_INVALID : *sources.begin();
}

String enum_label(String value) {
  return value.replace(",", " ").replace(":", " ");
}

} // namespace

// Convert an AJA UYVY (8-bit 4:2:2) frame buffer to RGBA in-place.
// src_uyvy  = UYVY interleaved, row_bytes per line
// dst_rgba  = output RGBA8 (R,G,B,A bytes), width*4 per line
static bool convert_uyvy_to_rgba(const uint8_t *src_uyvy, int row_bytes,
                                 uint8_t *dst_rgba, int width, int height) {
  // libyuv: UYVYToARGB → BGRA in memory (libyuv "ARGB")
  // Then ARGBToABGR converts BGRA → RGBA in memory (libyuv "ABGR" = Godot RGBA8)
  std::vector<uint8_t> argb(width * height * 4);
  if (libyuv::UYVYToARGB(src_uyvy, row_bytes, argb.data(), width * 4, width,
                         height) != 0) {
    return false;
  }
  return libyuv::ARGBToABGR(argb.data(), width * 4, dst_rgba, width * 4, width,
                             height) == 0;
}

AJAInput::AJAInput() { _frame_mutex = memnew(Mutex); }

AJAInput::~AJAInput() {
  close();
  memdelete(_frame_mutex);
  _frame_mutex = nullptr;
}

void AJAInput::_bind_methods() {
  ClassDB::bind_method(
      D_METHOD("open", "device", "channel", "video_format", "input_source",
               "pixel_format"),
      &AJAInput::open, DEFVAL((int64_t)NTV2_FORMAT_UNKNOWN),
      DEFVAL((int64_t)aja::INPUT_SOURCE_AUTO),
      DEFVAL((int64_t)aja::PIXEL_FORMAT_AUTO));
  ClassDB::bind_method(D_METHOD("close"), &AJAInput::close);
  ClassDB::bind_method(D_METHOD("is_open"), &AJAInput::is_open);
  ClassDB::bind_method(D_METHOD("is_enabled"), &AJAInput::is_enabled);
  ClassDB::bind_method(D_METHOD("set_enabled", "enabled"),
                       &AJAInput::set_enabled);
  ClassDB::bind_method(D_METHOD("get_device"), &AJAInput::get_device);
  ClassDB::bind_method(D_METHOD("set_device", "device"), &AJAInput::set_device);
  ClassDB::bind_method(D_METHOD("get_channel"), &AJAInput::get_channel);
  ClassDB::bind_method(D_METHOD("set_channel", "channel"),
                       &AJAInput::set_channel);
  ClassDB::bind_method(D_METHOD("get_input_source"),
                       &AJAInput::get_input_source);
  ClassDB::bind_method(D_METHOD("set_input_source", "input_source"),
                       &AJAInput::set_input_source);
  ClassDB::bind_method(D_METHOD("get_active_input_source"),
                       &AJAInput::get_active_input_source);
  ClassDB::bind_method(D_METHOD("get_video_format"),
                       &AJAInput::get_video_format);
  ClassDB::bind_method(D_METHOD("set_video_format", "video_format"),
                       &AJAInput::set_video_format);
  ClassDB::bind_method(D_METHOD("get_active_video_format"),
                       &AJAInput::get_active_video_format);
  ClassDB::bind_method(D_METHOD("get_pixel_format"),
                       &AJAInput::get_pixel_format);
  ClassDB::bind_method(D_METHOD("set_pixel_format", "pixel_format"),
                       &AJAInput::set_pixel_format);
  ClassDB::bind_method(D_METHOD("get_active_pixel_format"),
                       &AJAInput::get_active_pixel_format);
  ClassDB::bind_method(D_METHOD("get_texture"), &AJAInput::get_texture);
  ClassDB::bind_method(D_METHOD("set_texture", "texture"),
                       &AJAInput::set_texture);
  ClassDB::bind_method(D_METHOD("has_frame"), &AJAInput::has_frame);
  ClassDB::bind_method(D_METHOD("get_width"), &AJAInput::get_width);
  ClassDB::bind_method(D_METHOD("get_height"), &AJAInput::get_height);

  ClassDB::add_property("AJAInput", {Variant::BOOL, "enabled"}, "set_enabled",
                        "is_enabled");
  ClassDB::add_property("AJAInput",
                        {Variant::INT, "device", PROPERTY_HINT_ENUM},
                        "set_device", "get_device");
  ClassDB::add_property("AJAInput",
                        {Variant::INT, "channel", PROPERTY_HINT_ENUM},
                        "set_channel", "get_channel");
  ClassDB::add_property("AJAInput",
                        {Variant::INT, "input_source", PROPERTY_HINT_ENUM},
                        "set_input_source", "get_input_source");
  ClassDB::add_property("AJAInput",
                        {Variant::INT, "video_format", PROPERTY_HINT_ENUM},
                        "set_video_format", "get_video_format");
  ClassDB::add_property("AJAInput",
                        {Variant::INT, "pixel_format", PROPERTY_HINT_ENUM},
                        "set_pixel_format", "get_pixel_format");
  ClassDB::add_property(
      "AJAInput",
      {Variant::OBJECT, "texture", PROPERTY_HINT_RESOURCE_TYPE, "ImageTexture"},
      "set_texture", "get_texture");
}

void AJAInput::_ready() {
  set_process(true);
  if (_enabled) {
    set_enabled(true);
  }
}

void AJAInput::_process(double p_delta) {
  (void)p_delta;
  _update_texture();
}

void AJAInput::_exit_tree() { close(); }

void AJAInput::_validate_property(PropertyInfo &p_property) const {
  const String name = p_property.name;
  if (name == "device") {
    p_property.hint = PROPERTY_HINT_ENUM;
    p_property.hint_string = _get_device_hint_string();
  } else if (name == "channel") {
    p_property.hint = PROPERTY_HINT_ENUM;
    p_property.hint_string = _get_channel_hint_string();
  } else if (name == "input_source") {
    p_property.hint = PROPERTY_HINT_ENUM;
    p_property.hint_string = _get_input_source_hint_string();
  } else if (name == "video_format") {
    p_property.hint = PROPERTY_HINT_ENUM;
    p_property.hint_string = _get_video_format_hint_string();
  } else if (name == "pixel_format") {
    p_property.hint = PROPERTY_HINT_ENUM;
    p_property.hint_string = _get_pixel_format_hint_string();
  }
}

bool AJAInput::open(int p_device, int p_channel, int64_t p_video_format,
                    int64_t p_input_source, int64_t p_pixel_format) {
  close();
  _device = p_device;
  _channel = p_channel;
  _video_format = (NTV2VideoFormat)p_video_format;
  _input_source = p_input_source;
  _pixel_format = p_pixel_format;

  if (!CNTV2DeviceScanner::GetDeviceAtIndex((ULWord)p_device, _card)) {
    UtilityFunctions::printerr("[AJAInput] Could not open device ", p_device);
    return false;
  }

  if (!_card.IsDeviceReady()) {
    UtilityFunctions::printerr("[AJAInput] Device ", p_device, " not ready");
    close();
    return false;
  }

  if (!_card.features().CanDoCapture()) {
    UtilityFunctions::printerr("[AJAInput] Device ", p_device,
                               " does not support capture");
    close();
    return false;
  }

  if (!_card.AcquireStreamForApplication(aja::kAppSignature,
                                         int32_t(AJAProcess::GetPid()))) {
    UtilityFunctions::printerr("[AJAInput] Could not acquire device ",
                               p_device);
    close();
    return false;
  }
  _acquired = true;
  _card.SetTaskMode(NTV2_OEM_TASKS);

  _active_input_source =
      choose_input_source(_card, _input_source, _channel);
  if (!NTV2_IS_VALID_INPUT_SOURCE(_active_input_source)) {
    UtilityFunctions::printerr("[AJAInput] Device does not support input source ",
                               _input_source);
    close();
    return false;
  }
  _active_channel = NTV2InputSourceToChannel(_active_input_source);
  _channel = (int)_active_channel;
  if (!NTV2_IS_VALID_CHANNEL(_active_channel) ||
      _channel >= (int)_card.features().GetNumFrameStores()) {
    UtilityFunctions::printerr(
        "[AJAInput] Input source has no corresponding frame store");
    close();
    return false;
  }

  const bool do_multi_format = _card.features().CanDoMultiFormat() &&
                               !NTV2_INPUT_SOURCE_IS_HDMI(_active_input_source);
  if (_card.features().CanDoMultiFormat()) {
    _card.SetMultiFormatMode(do_multi_format);
  }

  // Configure bidirectional SDI connector as input.
  if (_card.features().HasBiDirectionalSDI() &&
      NTV2_INPUT_SOURCE_IS_SDI(_active_input_source)) {
    _card.SetSDITransmitEnable(_active_channel, false);
    _card.WaitForOutputVerticalInterrupt(NTV2_CHANNEL1, 10);
  }

  // Auto-detect or use specified video format.
  const NTV2VideoFormat detected_format =
      _card.GetInputVideoFormat(_active_input_source);
  _active_video_format = p_video_format != NTV2_FORMAT_UNKNOWN
                             ? (NTV2VideoFormat)p_video_format
                             : detected_format;
  if (!NTV2_IS_VALID_VIDEO_FORMAT(_active_video_format) ||
      !_card.features().CanDoVideoFormat(_active_video_format)) {
    UtilityFunctions::printerr("[AJAInput] No valid input signal on device ",
                               p_device, " input ",
                               (int64_t)_active_input_source);
    close();
    return false;
  }
  if (p_video_format != NTV2_FORMAT_UNKNOWN &&
      NTV2_IS_VALID_VIDEO_FORMAT(detected_format) &&
      detected_format != _active_video_format) {
    UtilityFunctions::printerr(
        "[AJAInput] Input format does not match selected video format");
    close();
    return false;
  }

  bool input_is_rgb = false;
  bool hdmi_converts_to_yuv = false;
  NTV2HDMIBitDepth input_bit_depth = NTV2_INVALID_HDMIBitDepth;
  if (NTV2_INPUT_SOURCE_IS_HDMI(_active_input_source)) {
    const ULWord hdmi_version = NTV2DeviceGetHDMIVersion(_card.GetDeviceID());
    NTV2LHIHDMIColorSpace input_color = NTV2_LHIHDMIColorSpaceYCbCr;
    _card.GetHDMIInputColor(input_color, _active_channel);
    input_is_rgb = input_color == NTV2_LHIHDMIColorSpaceRGB;
    _card.GetHDMIInBitDepth(input_bit_depth, _active_channel);
    if (hdmi_version == 1) {
      // KONA LHi-class HDMI widgets convert RGB input to YCbCr internally;
      // their RGB crosspoint is black even while RGB is reported on the wire.
      hdmi_converts_to_yuv = true;
      input_is_rgb = false;
    }
  }

  const bool has_csc =
      (int)_active_channel < (int)_card.features().GetNumCSCs();
  const bool can_abgr =
      _card.features().CanDoFrameBufferFormat(NTV2_FBF_ABGR) &&
      (input_is_rgb || has_csc);
  const bool can_rgb10 =
      _card.features().CanDoFrameBufferFormat(NTV2_FBF_10BIT_RGB) &&
      (input_is_rgb || has_csc);
  const bool can_yuv8 =
      _card.features().CanDoFrameBufferFormat(NTV2_FBF_8BIT_YCBCR) &&
      (!input_is_rgb || has_csc);

  if (_pixel_format == aja::PIXEL_FORMAT_AUTO) {
    if (input_is_rgb && input_bit_depth == NTV2_HDMI10Bit && can_rgb10) {
      _active_pixel_format = NTV2_FBF_10BIT_RGB;
    } else if (input_is_rgb && can_abgr) {
      _active_pixel_format = NTV2_FBF_ABGR;
    } else if (can_yuv8) {
      _active_pixel_format = NTV2_FBF_8BIT_YCBCR;
    } else if (can_abgr) {
      _active_pixel_format = NTV2_FBF_ABGR;
    } else {
      _active_pixel_format = NTV2_FBF_INVALID;
    }
  } else {
    _active_pixel_format = (NTV2PixelFormat)_pixel_format;
  }
  if (hdmi_converts_to_yuv &&
      _active_pixel_format != NTV2_FBF_8BIT_YCBCR && can_yuv8) {
    UtilityFunctions::push_warning(
        "[AJAInput] First-generation HDMI input captures the selected RGB "
        "format through YUV8");
    _active_pixel_format = NTV2_FBF_8BIT_YCBCR;
  }
  if (!NTV2_IS_VALID_FRAME_BUFFER_FORMAT(_active_pixel_format) ||
      (_active_pixel_format == NTV2_FBF_ABGR && !can_abgr) ||
      (_active_pixel_format == NTV2_FBF_10BIT_RGB && !can_rgb10) ||
      (_active_pixel_format == NTV2_FBF_8BIT_YCBCR && !can_yuv8) ||
      (_active_pixel_format != NTV2_FBF_ABGR &&
       _active_pixel_format != NTV2_FBF_10BIT_RGB &&
       _active_pixel_format != NTV2_FBF_8BIT_YCBCR)) {
    UtilityFunctions::printerr("[AJAInput] Unsupported capture pixel format ",
                               _pixel_format);
    close();
    return false;
  }

  // Get raster dimensions.
  NTV2FormatDescriptor fd(_active_video_format, _active_pixel_format,
                          NTV2_VANCMODE_OFF);
  if (!fd.IsValid()) {
    UtilityFunctions::printerr("[AJAInput] Invalid format descriptor");
    close();
    return false;
  }
  _width = (int)fd.GetRasterWidth();
  _height = (int)fd.GetRasterHeight(true);
  _device_stride = (int)fd.GetBytesPerRow();
  _transfer_bytes = (size_t)fd.GetTotalBytes();

  _card.EnableChannel(_active_channel);
  _card.SetVideoFormat(_active_video_format, false, false, _active_channel);
  _card.SetVANCMode(NTV2_VANCMODE_OFF, _active_channel);
  _card.SetReference(NTV2_REFERENCE_FREERUN);
  _card.SetFrameBufferFormat(_active_channel, _active_pixel_format);

  // Set up signal routing.
  const bool frame_is_rgb = NTV2_IS_FBF_RGB(_active_pixel_format);
  const NTV2OutputXptID source_output =
      GetInputSourceOutputXpt(_active_input_source, false, input_is_rgb);
  bool routed = false;
  if (input_is_rgb != frame_is_rgb) {
    routed =
        _card.Connect(GetCSCInputXptFromChannel(_active_channel),
                      source_output) &&
        _card.Connect(GetFrameStoreInputXptFromChannel(_active_channel),
                      GetCSCOutputXptFromChannel(_active_channel, false,
                                                 frame_is_rgb));
  } else {
    routed = _card.Connect(GetFrameStoreInputXptFromChannel(_active_channel),
                           source_output);
  }
  if (!routed) {
    UtilityFunctions::printerr("[AJAInput] Could not route selected input");
    close();
    return false;
  }
  if (NTV2_INPUT_SOURCE_IS_SDI(_active_input_source)) {
    _card.SetSDIInLevelBtoLevelAConversion(_active_channel, false);
  }

  // Subscribe to input vertical event.
  _card.EnableInputInterrupt(_active_channel);
  _card.SubscribeInputVerticalEvent(_active_channel);

  // Initialise AutoCirculate (3 device frame buffers, no audio).
  _card.AutoCirculateStop(_active_channel);
  if (!_card.AutoCirculateInitForInput(_active_channel, 3,
                                       NTV2_AUDIOSYSTEM_INVALID, 0)) {
    UtilityFunctions::printerr(
        "[AJAInput] AutoCirculateInitForInput failed for device ", p_device,
        " input ", (int64_t)_active_input_source);
    close();
    return false;
  }

  {
    MutexLock lock(*_frame_mutex);
    _latest_rgba.resize(_width * _height * 4);
    _has_frame = false;
    _texture_dirty = false;
  }

  if (!_card.AutoCirculateStart(_active_channel)) {
    UtilityFunctions::printerr("[AJAInput] AutoCirculateStart failed");
    close();
    return false;
  }

  _start_capture_thread();

  _open = true;
  _enabled = true;
  return true;
}

void AJAInput::close() {
  _stop_capture_thread();

  if (_card.IsOpen()) {
    if (_acquired) {
      if (NTV2_IS_VALID_INPUT_SOURCE(_active_input_source) &&
          NTV2_IS_VALID_CHANNEL(_active_channel)) {
        _card.AutoCirculateStop(_active_channel);
        _card.UnsubscribeInputVerticalEvent(_active_channel);
        _card.DisableChannel(_active_channel);
      }
      _card.ReleaseStreamForApplication(aja::kAppSignature,
                                        int32_t(AJAProcess::GetPid()));
    }
    _card.Close();
  }

  {
    MutexLock lock(*_frame_mutex);
    _latest_rgba.clear();
    _has_frame = false;
    _texture_dirty = false;
  }

  _open = false;
  _acquired = false;
  _enabled = false;
  _active_input_source = NTV2_INPUTSOURCE_INVALID;
  _active_video_format = NTV2_FORMAT_UNKNOWN;
  _active_pixel_format = NTV2_FBF_INVALID;
  _width = 0;
  _height = 0;
  _device_stride = 0;
  _transfer_bytes = 0;
}

bool AJAInput::is_open() const { return _open; }

bool AJAInput::is_enabled() const { return _enabled; }

void AJAInput::set_enabled(bool p_enabled) {
  if (_enabled == p_enabled && _open == p_enabled) {
    return;
  }
  if (p_enabled) {
    if (!open(_device, _channel, (int64_t)_video_format, _input_source,
              _pixel_format)) {
      _enabled = false;
    }
  } else {
    close();
  }
}

int AJAInput::get_device() const { return _device; }

void AJAInput::set_device(int p_device) {
  if (_device == p_device) {
    return;
  }
  _device = p_device;
  notify_property_list_changed();
  _restart_if_enabled();
}

int AJAInput::get_channel() const { return _channel; }

void AJAInput::set_channel(int p_channel) {
  if (_channel == p_channel) {
    return;
  }
  _channel = p_channel;
  _restart_if_enabled();
}

int64_t AJAInput::get_input_source() const { return _input_source; }

void AJAInput::set_input_source(int64_t p_input_source) {
  if (_input_source == p_input_source) {
    return;
  }
  _input_source = p_input_source;
  notify_property_list_changed();
  _restart_if_enabled();
}

int64_t AJAInput::get_active_input_source() const {
  return _open ? (int64_t)_active_input_source
               : (int64_t)aja::INPUT_SOURCE_AUTO;
}

int64_t AJAInput::get_video_format() const { return (int64_t)_video_format; }

void AJAInput::set_video_format(int64_t p_video_format) {
  if (_video_format == (NTV2VideoFormat)p_video_format) {
    return;
  }
  _video_format = (NTV2VideoFormat)p_video_format;
  _restart_if_enabled();
}

int64_t AJAInput::get_active_video_format() const {
  return _open ? (int64_t)_active_video_format
               : (int64_t)NTV2_FORMAT_UNKNOWN;
}

int64_t AJAInput::get_pixel_format() const { return _pixel_format; }

void AJAInput::set_pixel_format(int64_t p_pixel_format) {
  if (_pixel_format == p_pixel_format) {
    return;
  }
  _pixel_format = p_pixel_format;
  _restart_if_enabled();
}

int64_t AJAInput::get_active_pixel_format() const {
  return _open ? (int64_t)_active_pixel_format
               : (int64_t)aja::PIXEL_FORMAT_AUTO;
}

Ref<ImageTexture> AJAInput::get_texture() const { return _texture; }

void AJAInput::set_texture(Ref<ImageTexture> p_texture) {
  _texture = p_texture;
  MutexLock lock(*_frame_mutex);
  if (!_texture.is_null() && _has_frame) {
    _texture_dirty = true;
  }
}

bool AJAInput::has_frame() const {
  MutexLock lock(*_frame_mutex);
  return _has_frame;
}

int AJAInput::get_width() const { return _width; }

int AJAInput::get_height() const { return _height; }

void AJAInput::_capture_thread_loop() {
  const NTV2Channel channel = _active_channel;
  AUTOCIRCULATE_TRANSFER xfer;

  PackedByteArray transfer_buf;
  transfer_buf.resize((int64_t)_transfer_bytes);
  xfer.SetVideoBuffer(reinterpret_cast<PULWord>(transfer_buf.ptrw()),
                      (ULWord)transfer_buf.size());

  OS *os = OS::get_singleton();
  while (!_is_thread_stop_requested()) {
    AUTOCIRCULATE_STATUS status;
    _card.AutoCirculateGetStatus(channel, status);

    if (status.IsRunning() && status.HasAvailableInputFrame()) {
      if (!_card.AutoCirculateTransfer(channel, xfer)) {
        continue;
      }

      const uint8_t *src =
          reinterpret_cast<const uint8_t *>(transfer_buf.ptr());
      const int w = _width;
      const int h = _height;

      PackedByteArray rgba;
      rgba.resize(w * h * 4);
      uint8_t *dst = rgba.ptrw();
      bool ok = false;

      if (_active_pixel_format == NTV2_FBF_ABGR) {
        // ABGR in memory = R,G,B,A = Godot RGBA8. Direct copy.
        for (int y = 0; y < h; ++y) {
          const uint8_t *source_row =
              src + (size_t)y * (size_t)_device_stride;
          uint8_t *destination_row = dst + (size_t)y * (size_t)w * 4;
          memcpy(destination_row, source_row, (size_t)w * 4);
          // HDMI has no alpha channel; frame-store alpha can otherwise be 0.
          for (int x = 0; x < w; ++x) {
            destination_row[(size_t)x * 4 + 3] = 255;
          }
        }
        ok = true;
      } else if (_active_pixel_format == NTV2_FBF_10BIT_RGB) {
        for (int y = 0; y < h; ++y) {
          const uint32_t *source_row = reinterpret_cast<const uint32_t *>(
              src + (size_t)y * (size_t)_device_stride);
          uint8_t *destination_row = dst + (size_t)y * (size_t)w * 4;
          for (int x = 0; x < w; ++x) {
            const uint32_t rgb = source_row[x];
            destination_row[(size_t)x * 4 + 0] =
                (uint8_t)((rgb >> 2) & 0xff);
            destination_row[(size_t)x * 4 + 1] =
                (uint8_t)((rgb >> 12) & 0xff);
            destination_row[(size_t)x * 4 + 2] =
                (uint8_t)((rgb >> 22) & 0xff);
            destination_row[(size_t)x * 4 + 3] = 255;
          }
        }
        ok = true;
      } else {
        // UYVY → RGBA via libyuv
        ok = convert_uyvy_to_rgba(src, _device_stride, dst, w, h);
      }

      if (ok) {
        MutexLock lock(*_frame_mutex);
        _latest_rgba = rgba;
        _has_frame = true;
        _texture_dirty = true;
      }
    } else if (os) {
      os->delay_usec(1000);
    } else {
      break;
    }
  }
}

void AJAInput::_start_capture_thread() {
  if (_capture_thread.is_valid() && _capture_thread->is_started()) {
    return;
  }
  {
    MutexLock lock(*_frame_mutex);
    _thread_stop_requested = false;
  }
  _capture_thread.instantiate();
  const Error err = _capture_thread->start(
      callable_mp(this, &AJAInput::_capture_thread_loop), Thread::PRIORITY_HIGH);
  if (err != OK) {
    UtilityFunctions::printerr("[AJAInput] Could not start capture thread: ",
                               (int64_t)err);
    _capture_thread.unref();
  }
}

void AJAInput::_stop_capture_thread() {
  if (_capture_thread.is_null()) {
    return;
  }
  {
    MutexLock lock(*_frame_mutex);
    _thread_stop_requested = true;
  }
  if (_capture_thread->is_started()) {
    _capture_thread->wait_to_finish();
  }
  _capture_thread.unref();
}

bool AJAInput::_is_thread_stop_requested() const {
  MutexLock lock(*_frame_mutex);
  return _thread_stop_requested;
}

void AJAInput::_update_texture() {
  if (_texture.is_null()) {
    return;
  }
  PackedByteArray rgba;
  int width = 0;
  int height = 0;
  {
    MutexLock lock(*_frame_mutex);
    if (!_texture_dirty || !_has_frame || _latest_rgba.is_empty()) {
      return;
    }
    rgba = _latest_rgba;
    width = _width;
    height = _height;
    _texture_dirty = false;
  }

  if (width <= 0 || height <= 0) {
    return;
  }

  Ref<Image> image =
      Image::create_from_data(width, height, false, Image::FORMAT_RGBA8, rgba);
  if (image.is_null()) {
    return;
  }

  if (_texture->get_width() != width || _texture->get_height() != height ||
      _texture->get_format() != Image::FORMAT_RGBA8) {
    _texture->set_image(image);
  } else {
    _texture->update(image);
  }
}

void AJAInput::_restart_if_enabled() {
  if (!_enabled) {
    return;
  }
  close();
  if (!open(_device, _channel, (int64_t)_video_format, _input_source,
            _pixel_format)) {
    _enabled = false;
  }
}

String AJAInput::_get_device_hint_string() const {
  AJAVideoSystems *aja = AJAVideoSystems::get_singleton();
  if (!aja) {
    return "Device 0:0";
  }
  const Array devices = aja->get_devices();
  String hint;
  for (int i = 0; i < devices.size(); ++i) {
    const Dictionary d = devices[i];
    String name = d.get("display_name", String());
    if (name.is_empty()) {
      name = d.get("model_name", String());
    }
    if (name.is_empty()) {
      name = "Device " + String::num_int64(i);
    }
    name = name.replace(",", " ").replace(":", " ");
    if (!hint.is_empty()) {
      hint += ",";
    }
    hint += name + ":" + String::num_int64(i);
  }
  return hint.is_empty() ? "Device 0:0" : hint;
}

String AJAInput::_get_channel_hint_string() const {
  AJAVideoSystems *aja = AJAVideoSystems::get_singleton();
  Ref<AJADevice> device = aja ? aja->get_device(_device) : Ref<AJADevice>();
  const int num_inputs =
      device.is_valid() ? device->get_num_video_inputs() : 1;
  String hint;
  for (int i = 0; i < num_inputs; ++i) {
    if (!hint.is_empty()) {
      hint += ",";
    }
    hint += "Channel " + String::num_int64(i + 1) + ":" + String::num_int64(i);
  }
  return hint.is_empty() ? "Channel 1:0" : hint;
}

String AJAInput::_get_input_source_hint_string() const {
  String hint = "Auto (detect signal):" +
                String::num_int64((int64_t)aja::INPUT_SOURCE_AUTO);
  AJAVideoSystems *aja = AJAVideoSystems::get_singleton();
  Ref<AJADevice> device = aja ? aja->get_device(_device) : Ref<AJADevice>();
  if (device.is_null()) {
    return hint;
  }
  const Array sources = device->get_input_sources();
  for (int i = 0; i < sources.size(); ++i) {
    const Dictionary source = sources[i];
    String name = source.get("name", String());
    const String type = source.get("type", String());
    if (!type.is_empty() && !name.begins_with(type)) {
      name = type + String(" ") + name;
    }
    hint += "," + enum_label(name) + ":" +
            String::num_int64(source.get("id", (int64_t)0));
  }
  return hint;
}

String AJAInput::_get_video_format_hint_string() const {
  String hint = "Auto (detect signal):" +
                String::num_int64((int64_t)NTV2_FORMAT_UNKNOWN);
  AJAVideoSystems *aja = AJAVideoSystems::get_singleton();
  Ref<AJADevice> device = aja ? aja->get_device(_device) : Ref<AJADevice>();
  if (device.is_null()) {
    return hint;
  }
  const Array formats = device->get_video_formats();
  for (int i = 0; i < formats.size(); ++i) {
    const Dictionary format = formats[i];
    String name = format.get("name", String());
    if (name.is_empty()) {
      name = String::num_int64((int64_t)format.get("width", 0)) + "x" +
             String::num_int64((int64_t)format.get("height", 0));
    }
    hint += "," + enum_label(name) + ":" + String::num_int64(
                format.get("id", (int64_t)NTV2_FORMAT_UNKNOWN));
  }
  return hint;
}

String AJAInput::_get_pixel_format_hint_string() const {
  String hint = "Auto (match input):" +
                String::num_int64((int64_t)aja::PIXEL_FORMAT_AUTO);
  AJAVideoSystems *aja = AJAVideoSystems::get_singleton();
  Ref<AJADevice> device = aja ? aja->get_device(_device) : Ref<AJADevice>();
  if (device.is_null()) {
    return hint;
  }
  const Array formats = device->get_pixel_formats();
  for (int i = 0; i < formats.size(); ++i) {
    const Dictionary format = formats[i];
    const int64_t id = format.get("id", (int64_t)aja::PIXEL_FORMAT_AUTO);
    if (!device->can_input_pixel_format(_input_source, id)) {
      continue;
    }
    hint += "," + enum_label(format.get("name", String())) + ":" +
            String::num_int64(id);
  }
  return hint;
}
