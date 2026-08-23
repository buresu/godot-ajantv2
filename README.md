# godot-ajantv2

Godot AJA NTV2 Addon via GDExtension

## Install the AJA Desktop Software
Please download and install the driver from the following website.  
https://www.aja.com/support

## Build
```
git clone --recursive https://github.com/buresu/godot-ajantv2.git
cd godot-ajantv2
mkdir build && cd build

[Windows]
cmake -G "Visual Studio 18 2026" ..
cmake --build . --config [Debug|Release] --target install

[Mac, Linux]
cmake -DCMAKE_BUILD_TYPE=[Debug|Release] ..
cmake --build . --target install
```

## License
MIT License
