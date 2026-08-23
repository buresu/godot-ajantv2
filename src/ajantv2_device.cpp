#include "ajantv2_device.hpp"

#include <godot_cpp/core/class_db.hpp>

#include <ntv2publicinterface.h>

using namespace godot;

AJADevice::AJADevice() {}

AJADevice::~AJADevice() {}

void AJADevice::_bind_methods() {
  ClassDB::bind_method(D_METHOD("get_index"), &AJADevice::get_index);
  ClassDB::bind_method(D_METHOD("get_name"), &AJADevice::get_name);
  ClassDB::bind_method(D_METHOD("get_model"), &AJADevice::get_model);
  ClassDB::bind_method(D_METHOD("get_input_count"),
                       &AJADevice::get_input_count);
  ClassDB::bind_method(D_METHOD("get_output_count"),
                       &AJADevice::get_output_count);
  ClassDB::bind_method(D_METHOD("get_channel_count"),
                       &AJADevice::get_channel_count);
  ClassDB::bind_method(D_METHOD("supports_capture"),
                       &AJADevice::supports_capture);
  ClassDB::bind_method(D_METHOD("supports_playback"),
                       &AJADevice::supports_playback);
  ClassDB::bind_method(D_METHOD("get_video_formats"),
                       &AJADevice::get_video_formats);
  ClassDB::bind_method(D_METHOD("get_pixel_formats"),
                       &AJADevice::get_pixel_formats);
  ClassDB::bind_method(D_METHOD("get_input_sources"),
                       &AJADevice::get_input_sources);
  ClassDB::bind_method(D_METHOD("get_output_destinations"),
                       &AJADevice::get_output_destinations);
  ClassDB::bind_method(
      D_METHOD("supports_input_pixel_format", "source", "pixel_format"),
      &AJADevice::supports_input_pixel_format);
  ClassDB::bind_method(
      D_METHOD("supports_output_pixel_format", "channel", "pixel_format"),
      &AJADevice::supports_output_pixel_format);

  ClassDB::add_property("AJADevice", {Variant::INT, "index"}, "", "get_index");
  ClassDB::add_property("AJADevice", {Variant::STRING, "name"}, "", "get_name");
  ClassDB::add_property("AJADevice", {Variant::STRING, "model"}, "", "get_model");
  ClassDB::add_property("AJADevice", {Variant::INT, "input_count"}, "",
                        "get_input_count");
  ClassDB::add_property("AJADevice", {Variant::INT, "output_count"}, "",
                        "get_output_count");
  ClassDB::add_property("AJADevice", {Variant::INT, "channel_count"}, "",
                        "get_channel_count");
  ClassDB::add_property("AJADevice", {Variant::BOOL, "capture_supported"}, "",
                        "supports_capture");
  ClassDB::add_property("AJADevice", {Variant::BOOL, "playback_supported"}, "",
                        "supports_playback");
}

void AJADevice::setup(ULWord p_device_index) {
  _device_index = p_device_index;

  CNTV2Card card;
  if (!CNTV2DeviceScanner::GetDeviceAtIndex(p_device_index, card)) {
    return;
  }

  _display_name = aja::string_to_godot(card.GetDisplayName());
  _model_name = aja::string_to_godot(card.GetModelName());
  _num_video_inputs = (int)card.features().GetNumVideoInputs();
  _num_video_outputs = (int)card.features().GetNumVideoOutputs();
  _num_frame_stores = (int)card.features().GetNumFrameStores();
  _can_capture = card.features().CanDoCapture();
  _can_playback = card.features().CanDoPlayback();
  _supports_8bit_ycbcr =
      card.features().CanDoFrameBufferFormat(NTV2_FBF_8BIT_YCBCR);
  _supports_10bit_ycbcr =
      card.features().CanDoFrameBufferFormat(NTV2_FBF_10BIT_YCBCR);
  _supports_abgr = card.features().CanDoFrameBufferFormat(NTV2_FBF_ABGR);
  _supports_10bit_rgb =
      card.features().CanDoFrameBufferFormat(NTV2_FBF_10BIT_RGB);
  _num_cscs = (int)card.features().GetNumCSCs();

  // Enumerate supported video formats
  NTV2VideoFormatSet formats;
  NTV2DeviceGetSupportedVideoFormats(card.GetDeviceID(), formats);
  _video_formats.clear();
  for (const NTV2VideoFormat fmt : formats) {
    Dictionary d;
    d["id"] = (int64_t)fmt;
    d["name"] = aja::string_to_godot(::NTV2VideoFormatToString(fmt));
    NTV2FormatDescriptor fd(fmt, NTV2_FBF_ABGR);
    d["width"] = (int64_t)fd.GetRasterWidth();
    d["height"] = (int64_t)fd.GetRasterHeight();
    d["progressive"] = (bool)IsProgressivePicture(fmt);
    d["frame_rate"] =
        ::GetFramesPerSecond(::GetNTV2FrameRateFromVideoFormat(fmt));
    _video_formats.push_back(d);
  }

  NTV2InputSourceSet input_sources;
  NTV2DeviceGetSupportedInputSources(card.GetDeviceID(), input_sources,
                                     NTV2_IOKINDS_ALL);
  _input_sources.clear();
  for (const NTV2InputSource input_source : input_sources) {
    if (!NTV2_INPUT_SOURCE_IS_SDI(input_source) &&
        !NTV2_INPUT_SOURCE_IS_HDMI(input_source)) {
      continue;
    }
    Dictionary d;
    d["id"] = (int64_t)input_source;
    d["name"] =
        aja::string_to_godot(NTV2InputSourceToString(input_source, true));
    d["channel"] = (int64_t)NTV2InputSourceToChannel(input_source);
    d["type"] = NTV2_INPUT_SOURCE_IS_HDMI(input_source) ? "HDMI" : "SDI";
    _input_sources.push_back(d);
  }

  NTV2OutputDestinations destinations;
  NTV2DeviceGetSupportedOutputDests(card.GetDeviceID(), destinations);
  _output_destinations.clear();
  for (const NTV2OutputDestination destination : destinations) {
    if (!NTV2_OUTPUT_DEST_IS_SDI(destination) &&
        !NTV2_OUTPUT_DEST_IS_HDMI(destination)) {
      continue;
    }
    Dictionary d;
    d["id"] = (int64_t)destination;
    d["name"] =
        aja::string_to_godot(NTV2OutputDestinationToString(destination, true));
    d["channel"] =
        (int64_t)NTV2OutputDestinationToChannel(destination);
    d["type"] = NTV2_OUTPUT_DEST_IS_HDMI(destination) ? "HDMI" : "SDI";
    _output_destinations.push_back(d);
  }
}

int AJADevice::get_index() const { return (int)_device_index; }

String AJADevice::get_name() const { return _display_name; }

String AJADevice::get_model() const { return _model_name; }

int AJADevice::get_input_count() const { return _num_video_inputs; }

int AJADevice::get_output_count() const { return _num_video_outputs; }

int AJADevice::get_channel_count() const { return _num_frame_stores; }

bool AJADevice::supports_capture() const { return _can_capture; }

bool AJADevice::supports_playback() const { return _can_playback; }

Array AJADevice::get_video_formats() const { return _video_formats; }

Array AJADevice::get_pixel_formats() const {
  Array formats;
  if (_supports_8bit_ycbcr) {
    Dictionary ycbcr;
    ycbcr["id"] = (int64_t)NTV2_FBF_8BIT_YCBCR;
    ycbcr["name"] = "8-bit YCbCr (UYVY)";
    formats.push_back(ycbcr);
  }
  if (_supports_10bit_ycbcr) {
    Dictionary ycbcr;
    ycbcr["id"] = (int64_t)NTV2_FBF_10BIT_YCBCR;
    ycbcr["name"] = "10-bit YCbCr (v210)";
    formats.push_back(ycbcr);
  }
  if (_supports_abgr) {
    Dictionary abgr;
    abgr["id"] = (int64_t)NTV2_FBF_ABGR;
    abgr["name"] = "ABGR";
    formats.push_back(abgr);
  }
  if (_supports_10bit_rgb) {
    Dictionary rgb10;
    rgb10["id"] = (int64_t)NTV2_FBF_10BIT_RGB;
    rgb10["name"] = "10-bit RGB";
    formats.push_back(rgb10);
  }
  return formats;
}

Array AJADevice::get_input_sources() const { return _input_sources; }

Array AJADevice::get_output_destinations() const {
  return _output_destinations;
}

bool AJADevice::supports_input_pixel_format(int64_t p_source,
                                            int64_t p_pixel_format) const {
  if (p_source != aja::AUTO) {
    const NTV2InputSource source = (NTV2InputSource)p_source;
    if (!NTV2_IS_VALID_INPUT_SOURCE(source)) {
      return false;
    }
  }
  if (p_pixel_format == aja::PIXEL_FORMAT_AUTO) {
    return _supports_8bit_ycbcr || _supports_abgr || _supports_10bit_rgb;
  }
  if (p_pixel_format == aja::PIXEL_FORMAT_8BIT_YCBCR) {
    return _supports_8bit_ycbcr;
  }
  if (p_pixel_format == aja::PIXEL_FORMAT_ABGR) {
    return _supports_abgr;
  }
  if (p_pixel_format == aja::PIXEL_FORMAT_10BIT_RGB) {
    return _supports_10bit_rgb;
  }
  return false;
}

bool AJADevice::supports_output_pixel_format(int p_channel,
                                             int64_t p_pixel_format) const {
  if (p_pixel_format == aja::PIXEL_FORMAT_AUTO) {
    return _supports_8bit_ycbcr ||
           (_supports_abgr && p_channel >= 0 && p_channel < _num_cscs) ||
           _supports_10bit_ycbcr;
  }
  if (p_pixel_format == aja::PIXEL_FORMAT_8BIT_YCBCR) {
    return _supports_8bit_ycbcr;
  }
  if (p_pixel_format == aja::PIXEL_FORMAT_10BIT_YCBCR) {
    return _supports_10bit_ycbcr;
  }
  if (p_pixel_format == aja::PIXEL_FORMAT_ABGR) {
    return _supports_abgr && p_channel >= 0 && p_channel < _num_cscs;
  }
  return false;
}
