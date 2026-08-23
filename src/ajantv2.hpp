#pragma once

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/templates/vector.hpp>
#include <godot_cpp/variant/array.hpp>

#include "ajantv2_common.hpp"
#include "ajantv2_device.hpp"

namespace godot {

class AJAManager : public Object {
  GDCLASS(AJAManager, Object)

public:
  static constexpr int64_t AUTO = aja::AUTO;
  using PixelFormat = aja::PixelFormat;
  static constexpr PixelFormat PIXEL_FORMAT_8BIT_YCBCR =
      aja::PIXEL_FORMAT_8BIT_YCBCR;
  static constexpr PixelFormat PIXEL_FORMAT_10BIT_YCBCR =
      aja::PIXEL_FORMAT_10BIT_YCBCR;
  static constexpr PixelFormat PIXEL_FORMAT_ABGR = aja::PIXEL_FORMAT_ABGR;
  static constexpr PixelFormat PIXEL_FORMAT_10BIT_RGB =
      aja::PIXEL_FORMAT_10BIT_RGB;

  static AJAManager *get_singleton();

  AJAManager();
  ~AJAManager() override;

  void scan_devices();
  int get_device_count() const;
  Array get_devices() const;
  Ref<AJADevice> get_device(int p_index) const;

protected:
  static void _bind_methods();

private:
  static AJAManager *_singleton;
  Vector<Ref<AJADevice>> _devices;

  void _clear_devices();
};

} // namespace godot
