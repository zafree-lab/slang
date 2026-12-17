# Slang (Universal Engine Bridge Edition)

Fork ของ [shader-slang/slang](https://github.com/shader-slang/slang) ที่ตัดไฟล์เอกสาร/ตัวอย่าง/CI ที่ไม่จำเป็นออก และเพิ่ม **Full C-ABI + C++17 RAII API** (`slang-c-api`) สำหรับเชื่อมตัว Slang Shader Compiler เข้ากับเอ็นจิ้นเกมทุกภาษา (C, C++, C#, Rust, Python ฯลฯ)

## ฟีเจอร์หลักของ `slang-c-api`
- **Pure C11 ABI (`include/slang-c.h`)**: Opaque handles, zero COM/C++ boilerplate, ข้ามขอบเขต DLL/SO ได้ปลอดภัย
- **C++17 RAII Wrapper (`include/slang-cpp.hpp`)**: Header-only move-only RAII + lambda VFS adapter
- **Multi-Target Compiler**: คอมไพล์ Slang / HLSL / GLSL เป็น SPIR-V, GLSL, HLSL, DXIL, DXBC, MSL, WGSL, CUDA, Host VM
- **Full Reflection**: `ProgramLayout`, `EntryPointLayout`, `VarLayout`, `TypeLayout`, binding/space/offset และ export เป็น JSON
- **Engine VFS & Diagnostics Hooks**: โหลดไฟล์ `#include` / `import` จาก PAK/VPK/WAD ผ่าน callback + ส่ง log เข้าระบบของเอ็นจิ้น
- **Precompiled IR & Hot-Reload**: Serialize/โหลดโมดูล IR, เช็กความใหม่ (`isBinaryModuleUpToDate`), และ entry-point hash สำหรับ shader cache
- **Host VM Bytecode Runner**: คอมไพล์และรัน Slang bytecode บน CPU ผ่าน `slangc_vm_*`

## Build & Test (Windows / MSVC + Ninja)
```bash
cmake -S . -B build -G "Ninja Multi-Config" ^
  -DSLANG_ENABLE_TESTS=OFF -DSLANG_ENABLE_EXAMPLES=OFF ^
  -DSLANG_ENABLE_GFX=OFF -DSLANG_ENABLE_SLANG_RHI=OFF ^
  -DSLANG_ENABLE_SLANGD=OFF -DSLANG_ENABLE_SLANGI=OFF ^
  -DSLANG_ENABLE_REPLAYER=OFF -DSLANG_SLANG_LLVM_FLAVOR=DISABLE ^
  -DSLANG_ENABLE_C_API=ON -DSLANG_ENABLE_C_API_TESTS=ON

cmake --build build --config Release --target slang-c-api test-slang-c test-slang-cpp --parallel
```

รันเทส:
```bash
build/Release/bin/test-slang-c.exe
build/Release/bin/test-slang-cpp.exe
```

## ตัวอย่างใช้งานเร็วๆ (C)
```c
#include "slang-c.h"

SlangCGlobalSession* gs = NULL;
slangc_global_session_create(true, &gs);

SlangCQuickCompileDesc q = {0};
q.source_code   = "[shader(\"fragment\")] float4 main() : SV_Target { return float4(1,0,0,1); }";
q.virtual_path  = "red.slang";
q.entry_point   = "main";
q.target_format = SLANGC_TARGET_SPIRV;
q.profile       = "spirv_1_5";

SlangCBlob *code = NULL, *json = NULL, *diag = NULL;
slangc_compile_quick(gs, &q, &code, &json, &diag);
```

## ไฟล์สำคัญ
- `include/slang-c.h` — Full C-ABI header
- `include/slang-cpp.hpp` — Header-only C++17 RAII wrapper
- `source/slang-c-api/slang-c-api.cpp` — Implementation
- `source/slang-c-api/tests/` — ชุดเทส C11 และ C++17

## License
Apache-2.0 with LLVM-exception (ตามต้นฉบับ [shader-slang/slang](LICENSE))
