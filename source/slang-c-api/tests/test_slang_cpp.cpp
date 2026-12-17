/**
 * @file test_slang_cpp.cpp
 * @brief C++17 RAII wrapper test suite verifying slang-cpp.hpp.
 */

#include "slang-cpp.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>

#define CHECK(cond, msg)                                                      \
    do                                                                        \
    {                                                                         \
        if (!(cond))                                                          \
        {                                                                     \
            std::fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
            return 1;                                                         \
        }                                                                     \
    } while (0)

int main()
{
    std::printf("=== Slang C++17 RAII Wrapper Test ===\n");

    auto global = slangc::GlobalSession::create(true);
    CHECK(global, "GlobalSession::create");
    CHECK(global.isTargetSupported(SLANGC_TARGET_HLSL), "HLSL supported");
    CHECK(global.isTargetSupported(SLANGC_TARGET_GLSL), "GLSL supported");
    std::printf("[INFO] Downstream glslang SPIR-V support: %s\n",
                global.isTargetSupported(SLANGC_TARGET_SPIRV) ? "yes" : "no (direct SPIR-V emit still works)");

    /* Lambda-based VFS */
    std::unordered_map<std::string, std::string> virtualFiles = {
        {"engine/color.slang", "module color; public float3 boost(float3 c) { return c * 1.5; }\n"},
        {"color.slang", "module color; public float3 boost(float3 c) { return c * 1.5; }\n"},
    };

    slangc::VfsAdapter vfs([&](std::string_view path, std::vector<uint8_t>& outBytes) -> bool {
        auto it = virtualFiles.find(std::string(path));
        if (it == virtualFiles.end())
            return false;
        outBytes.assign(it->second.begin(), it->second.end());
        return true;
    });

    SlangCTargetDesc target{};
    target.format = SLANGC_TARGET_SPIRV;
    target.profile = "spirv_1_5";
    target.emit_spirv_directly = true;

    const char* searchPaths[] = {"engine"};
    SlangCSessionDesc sdesc{};
    sdesc.targets = &target;
    sdesc.target_count = 1;
    sdesc.search_paths = searchPaths;
    sdesc.search_path_count = 1;
    sdesc.file_system = vfs.callbacks();

    auto session = global.createSession(sdesc);
    CHECK(session, "createSession");

    const char* src = R"(
        import color;
        struct FrameData { float4x4 viewProj; float time; };
        ConstantBuffer<FrameData> frame;
        [shader("vertex")]
        float4 vsMain(float3 pos : POSITION) : SV_Position {
            float3 p = boost(pos);
            return mul(frame.viewProj, float4(p, 1.0));
        }
    )";

    slangc::Blob diag;
    auto mod = session.loadModuleFromSourceString("hero_vs", "virtual/hero_vs.slang", src, &diag);
    if (!mod)
        std::fprintf(stderr, "Diagnostics: %s\n", diag.c_str());
    CHECK(mod, "loadModuleFromSourceString");

    auto ep = mod.findEntryPoint("vsMain");
    CHECK(ep, "findEntryPoint vsMain");

    auto modComp = mod.asComponent();
    auto epComp = ep.asComponent();
    auto composite = session.createComposite({modComp.get(), epComp.get()}, &diag);
    CHECK(composite, "createComposite");

    auto linked = composite.link(&diag);
    CHECK(linked, "link");

    auto code = linked.entryPointCode(0, 0, &diag);
    CHECK(code && code.size() > 16, "entryPointCode SPIR-V");

    auto layout = linked.layout(0);
    CHECK(layout && layout.parameterCount() >= 1, "ProgramLayout reflection");
    auto epLayout = layout.findEntryPoint("vsMain");
    CHECK(epLayout && epLayout.stage() == SLANGC_STAGE_VERTEX, "EntryPointLayout stage == VERTEX");

    auto json = layout.toJson();
    CHECK(json && json.toString().find("FrameData") != std::string::npos, "Reflection JSON has FrameData");
    std::printf("[OK] C++ RAII compiled SPIR-V (%zu bytes) & reflected '%s'\n", code.size(), epLayout.name());

    /* Precompiled IR round-trip */
    auto ir = mod.serialize();
    CHECK(ir && ir.size() > 0, "serialize IR");
    auto sess2 = global.createSession(sdesc);
    auto mod2 = sess2.loadModuleFromIR("hero_vs", "virtual/hero_vs.slang", ir.data(), ir.size(), &diag);
    CHECK(mod2, "loadModuleFromIR");
    std::printf("[OK] C++ RAII IR round-trip (%zu bytes)\n", ir.size());

    std::printf("=== ALL C++17 TESTS PASSED ===\n");
    return 0;
}
