#pragma once

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include "ajantv2_common.hpp"

namespace godot {

class AJADevice : public RefCounted {
  GDCLASS(AJADevice, RefCounted)

public:
  AJADevice();
  ~AJADevice() override;

  void setup(ULWord p_device_index);

  int get_index() const;
  String get_name() const;
  String get_model() const;
  int get_input_count() const;
  int get_output_count() const;
  int get_channel_count() const;
  bool supports_capture() const;
  bool supports_playback() const;
  Array get_video_formats() const;
  Array get_pixel_formats() const;
  Array get_input_sources() const;
  Array get_output_destinations() const;
  bool supports_input_pixel_format(int64_t p_source,
                                   int64_t p_pixel_format) const;
  bool supports_output_pixel_format(int p_channel,
                                    int64_t p_pixel_format) const;

protected:
  static void _bind_methods();

private:
  ULWord _device_index = 0;
  String _display_name;
  String _model_name;
  int _num_video_inputs = 0;
  int _num_video_outputs = 0;
  int _num_frame_stores = 0;
  bool _can_capture = false;
  bool _can_playback = false;
  bool _supports_8bit_ycbcr = false;
  bool _supports_10bit_ycbcr = false;
  bool _supports_abgr = false;
  bool _supports_10bit_rgb = false;
  int _num_cscs = 0;
  Array _video_formats;
  Array _input_sources;
  Array _output_destinations;
};

} // namespace godot
