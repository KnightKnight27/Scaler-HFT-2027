vcpkg install quill:x64-windows flatbuffers:x64-windows glaze:x64-windows
vcpkg integrate install
# Linux Dependency Setup Instructions

This project targets Linux for low-latency HFT development. The following dependencies are required:

- Boost (for Asio TCP networking)
- fmt (for fast logging)
- Optionally: Quill (async logging), FlatBuffers (internal serialization), Glaze (fast JSON)

## Recommended: vcpkg (Cross-platform C++ package manager)

### 1. Install vcpkg (if not already installed)
```
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg
./bootstrap-vcpkg.sh
```

### 2. Install dependencies
```
./vcpkg install boost-asio fmt
```
For optional libraries:
```
./vcpkg install quill flatbuffers glaze
```

### 3. Integrate vcpkg with CMake
```
./vcpkg integrate install
```

### 4. Build with CMake
From your project root:
```
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE="[vcpkg-root]/scripts/buildsystems/vcpkg.cmake"
cmake --build build
```
Replace [vcpkg-root] with the path to your vcpkg directory.

---

## Alternative: System Package Manager

On Ubuntu/Debian:
```
sudo apt update
sudo apt install libboost-all-dev libfmt-dev
```
For optional libraries:
```
sudo apt install libflatbuffers-dev
# Quill and Glaze may require manual build or vcpkg
```

---

## Next Steps
- After installing dependencies, update CMakeLists.txt to link Boost::asio, fmt, etc.
- Let me know if you want the CMake files updated for vcpkg or pkg-config/manual linking.
