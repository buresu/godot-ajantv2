#include "ajantv2.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <ntv2publicinterface.h>

using namespace godot;

AJAManager *AJAManager::_singleton = nullptr;

AJAManager::AJAManager() {
  _singleton = this;
  scan_devices();
}

AJAManager::~AJAManager() {
  _clear_devices();
  _singleton = nullptr;
}

AJAManager *AJAManager::get_singleton() { return _singleton; }

void AJAManager::_bind_methods() {
  ClassDB::bind_method(D_METHOD("scan_devices"), &AJAManager::scan_devices);
  ClassDB::bind_method(D_METHOD("get_device_count"),
                       &AJAManager::get_device_count);
  ClassDB::bind_method(D_METHOD("get_devices"), &AJAManager::get_devices);
  ClassDB::bind_method(D_METHOD("get_device", "device_index"),
                       &AJAManager::get_device);

  ClassDB::add_property("AJAManager", {Variant::INT, "device_count"}, "",
                        "get_device_count");
  ClassDB::add_property("AJAManager", {Variant::ARRAY, "devices"}, "",
                        "get_devices");

  BIND_CONSTANT(AUTO);
  BIND_ENUM_CONSTANT(PIXEL_FORMAT_8BIT_YCBCR);
  BIND_ENUM_CONSTANT(PIXEL_FORMAT_10BIT_YCBCR);
  BIND_ENUM_CONSTANT(PIXEL_FORMAT_ABGR);
  BIND_ENUM_CONSTANT(PIXEL_FORMAT_10BIT_RGB);
}

void AJAManager::_clear_devices() { _devices.clear(); }

void AJAManager::scan_devices() {
  _clear_devices();

  for (ULWord i = 0;; i++) {
    CNTV2Card card;
    if (!CNTV2DeviceScanner::GetDeviceAtIndex(i, card)) {
      break;
    }
    Ref<AJADevice> device;
    device.instantiate();
    device->setup(i);
    _devices.push_back(device);
  }
}

int AJAManager::get_device_count() const {
  return static_cast<int>(_devices.size());
}

Array AJAManager::get_devices() const {
  Array result;
  for (int i = 0; i < _devices.size(); ++i) {
    result.push_back(_devices[i]);
  }
  return result;
}

Ref<AJADevice> AJAManager::get_device(int p_index) const {
  if (p_index < 0 || p_index >= get_device_count()) {
    return Ref<AJADevice>();
  }
  return _devices[p_index];
}
