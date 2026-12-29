#pragma once

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/templates/mutex.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/thread.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include "ajantv2_common.hpp"

namespace godot {

class AJAInput : public Node {
  GDCLASS(AJAInput, Node)

public:
  AJAInput();
  ~AJAInput() override;

  void _ready() override;
  void _process(double p_delta) override;
  void _exit_tree() override;
  void _validate_property(PropertyInfo &p_property) const;

  bool start();
  void stop();
  bool is_running() const;

  bool is_enabled() const;
  void set_enabled(bool p_enabled);
  int get_device_index() const;
  void set_device_index(int p_device_index);
  int get_channel() const;
  void set_channel(int p_channel);
  int get_active_channel() const;
  int64_t get_source() const;
  void set_source(int64_t p_source);
  int64_t get_active_source() const;
  int64_t get_video_format() const;
  void set_video_format(int64_t p_video_format);
  int64_t get_active_video_format() const;
  int64_t get_pixel_format() const;
  void set_pixel_format(int64_t p_pixel_format);
  int64_t get_active_pixel_format() const;
  Ref<ImageTexture> get_texture() const;
  void set_texture(Ref<ImageTexture> p_texture);
  bool has_frame() const;
  Vector2i get_frame_size() const;

protected:
  static void _bind_methods();

private:
  bool _open_device();
  void _close_device();
  void _capture_thread_loop();
  bool _start_capture_thread();
  void _stop_capture_thread();
  bool _is_thread_stop_requested() const;
  void _update_texture();
  void _restart_if_enabled();
  String _get_device_hint_string() const;
  String _get_channel_hint_string() const;
  String _get_input_source_hint_string() const;
  String _get_video_format_hint_string() const;
  String _get_pixel_format_hint_string() const;

  CNTV2Card _card;
  int _device = 0;
  int _channel = -1;
  int64_t _input_source = aja::AUTO;
  NTV2InputSource _active_input_source = NTV2_INPUTSOURCE_INVALID;
  NTV2Channel _active_channel = NTV2_CHANNEL1;
  int64_t _video_format = aja::AUTO;
  NTV2VideoFormat _active_video_format = NTV2_FORMAT_UNKNOWN;
  int64_t _pixel_format = aja::PIXEL_FORMAT_AUTO;
  NTV2PixelFormat _active_pixel_format = NTV2_FBF_INVALID;
  int _width = 0;
  int _height = 0;
  int _device_stride = 0;
  size_t _transfer_bytes = 0;
  bool _open = false;
  bool _acquired = false;
  bool _channel_configured = false;
  bool _enabled = false;
  bool _thread_stop_requested = false;
  bool _has_frame = false;
  bool _texture_dirty = false;

  mutable Mutex *_frame_mutex = nullptr;
  Ref<Thread> _capture_thread;
  PackedByteArray _latest_rgba;
  Ref<ImageTexture> _texture;
};

} // namespace godot
