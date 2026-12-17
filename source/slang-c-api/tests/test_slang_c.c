/**
 * @file test_slang_c.c
 * @brief Pure C11 test suite verifying slang-c.h (Full C-ABI Universal Engine Bridge).
 */

#include "slang-c.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond, msg)                                                      \
    do                                                                        \
    {                                                                         \
        if (!(cond))                                                          \
        {                                                                     \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
            return 1;                                                         \
        }                                                                     \
    } while (0)

/* =========================================================================
 * Mock Engine VFS (simulates PAK / VPK / WAD archive)
 * ========================================================================= */
typedef struct MockVfsEntry
{
    const char* path;
    const char* content;
} MockVfsEntry;

static const MockVfsEntry g_mock_pak[] = {
    {
        "pak/common_math.slang",
        "module common_math;\n"
        "public float3 applyTint(float3 color, float3 tint) { return color * tint; }\n"
    },
    {
        "common_math.slang",
        "module common_math;\n"
        "public float3 applyTint(float3 color, float3 tint) { return color * tint; }\n"
    },
    {
        "pak/defines.hlsl",
        "#define ENGINE_GAIN 2.0f\n"
    }
};

static SlangCResult mock_vfs_load(
    const char* path,
    void** out_data,
    size_t* out_size,
    void* user_data)
{
    (void)user_data;
    size_t count = sizeof(g_mock_pak) / sizeof(g_mock_pak[0]);
    for (size_t i = 0; i < count; ++i)
    {
        if (strcmp(path, g_mock_pak[i].path) == 0)
        {
            size_t len = strlen(g_mock_pak[i].content);
            char* copy = (char*)malloc(len);
            if (!copy) return SLANGC_E_OUT_OF_MEMORY;
            memcpy(copy, g_mock_pak[i].content, len);
            *out_data = copy;
            *out_size = len;
            return SLANGC_OK;
        }
    }
    return SLANGC_E_NOT_FOUND;
}

static void mock_vfs_free(void* data, void* user_data)
{
    (void)user_data;
    free(data);
}

static int g_diag_count = 0;
static void test_diag_cb(const char* msg, void* ud)
{
    (void)ud;
    if (msg && msg[0] != '\0')
        g_diag_count++;
}

int main(void)
{
    int maj = 0, min = 0, pat = 0;
    slangc_get_api_version(&maj, &min, &pat);
    printf("=== Slang Full C-ABI Test (v%d.%d.%d) ===\n", maj, min, pat);
    CHECK(maj == 1, "API major version should be 1");

    SlangCGlobalSession* global = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_global_session_create(true, &global)), "create global session");
    CHECK(global != NULL, "global session non-null");
    printf("[OK] GlobalSession created (build: %s)\n", slangc_global_session_get_build_tag(global));

    /* ---------------------------------------------------------------------
     * Test 1: Multi-target compile (SPIR-V + GLSL + WGSL) + VFS + Reflection
     * --------------------------------------------------------------------- */
    SlangCTargetDesc targets[3];
    memset(targets, 0, sizeof(targets));

    targets[0].format = SLANGC_TARGET_SPIRV;
    targets[0].profile = "spirv_1_5";
    targets[0].optimization_level = SLANGC_OPT_DEFAULT;
    targets[0].emit_spirv_directly = true;

    targets[1].format = SLANGC_TARGET_GLSL;
    targets[1].profile = "glsl_450";
    targets[1].optimization_level = SLANGC_OPT_DEFAULT;

    targets[2].format = SLANGC_TARGET_WGSL;
    targets[2].profile = NULL;
    targets[2].optimization_level = SLANGC_OPT_DEFAULT;

    SlangCFileSystemCallbacks vfs;
    memset(&vfs, 0, sizeof(vfs));
    vfs.load_file = mock_vfs_load;
    vfs.free_buffer = mock_vfs_free;
    vfs.fallback_to_os_fs = false;

    const char* search_paths[1] = { "pak" };
    SlangCPreprocessorMacro macros[1] = { { "USE_TINT", "1" } };

    SlangCSessionDesc sdesc;
    memset(&sdesc, 0, sizeof(sdesc));
    sdesc.targets = targets;
    sdesc.target_count = 3;
    sdesc.search_paths = search_paths;
    sdesc.search_path_count = 1;
    sdesc.macros = macros;
    sdesc.macro_count = 1;
    sdesc.default_matrix_layout = SLANGC_MATRIX_LAYOUT_ROW_MAJOR;
    sdesc.file_system = &vfs;
    sdesc.diagnostic_callback = test_diag_cb;

    SlangCSession* session = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_session_create(global, &sdesc, &session)), "create session");

    const char* shader_src =
        "#include \"defines.hlsl\"\n"
        "import common_math;\n"
        "struct Uniforms { float4x4 mvp; float3 tint; float pad; };\n"
        "ConstantBuffer<Uniforms> ubo : register(b0, space0);\n"
        "Texture2D<float4> albedoTex : register(t1, space0);\n"
        "SamplerState linearSampler : register(s2, space0);\n"
        "[shader(\"fragment\")]\n"
        "float4 fsMain(float2 uv : TEXCOORD0) : SV_Target0 {\n"
        "    float4 c = albedoTex.Sample(linearSampler, uv);\n"
        "#ifdef USE_TINT\n"
        "    c.rgb = applyTint(c.rgb, ubo.tint) * ENGINE_GAIN;\n"
        "#endif\n"
        "    return c;\n"
        "}\n";

    SlangCModule* mod = NULL;
    SlangCBlob* diag = NULL;
    SlangCResult res = slangc_session_load_module_from_source_string(
        session, "test_pbr", "virtual/test_pbr.slang", shader_src, &mod, &diag);
    if (SLANGC_FAILED(res))
    {
        fprintf(stderr, "Diagnostics: %s\n", slangc_blob_cstr(diag));
    }
    slangc_blob_release(diag);
    CHECK(SLANGC_SUCCEEDED(res) && mod != NULL, "load module with VFS include + import");
    printf("[OK] Module '%s' loaded via custom VFS (deps: %d)\n",
           slangc_module_get_name(mod),
           slangc_module_get_dependency_file_count(mod));

    SlangCEntryPoint* ep = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_module_find_entry_point_by_name(mod, "fsMain", &ep)), "find fsMain");

    SlangCComponentType* mod_comp = slangc_module_as_component(mod);
    SlangCComponentType* ep_comp = slangc_entry_point_as_component(ep);
    SlangCComponentType* parts[2] = { mod_comp, ep_comp };
    SlangCComponentType* composite = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_session_create_composite(session, parts, 2, &composite, &diag)), "create composite");
    slangc_blob_release(diag);

    SlangCComponentType* linked = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_component_link(composite, &linked, &diag)), "link composite");
    slangc_blob_release(diag);

    /* Compile to SPIR-V (target 0), GLSL (target 1), WGSL (target 2) */
    SlangCBlob* spirv = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_component_get_entry_point_code(linked, 0, 0, &spirv, &diag)), "compile SPIR-V");
    slangc_blob_release(diag);
    CHECK(slangc_blob_size(spirv) > 16, "SPIR-V non-empty");
    const uint32_t* spv_words = (const uint32_t*)slangc_blob_data(spirv);
    CHECK(spv_words[0] == 0x07230203u, "SPIR-V magic number");
    printf("[OK] SPIR-V compiled (%zu bytes, magic=0x%08X)\n", slangc_blob_size(spirv), spv_words[0]);
    slangc_blob_release(spirv);

    SlangCBlob* glsl = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_component_get_entry_point_code(linked, 0, 1, &glsl, &diag)), "compile GLSL");
    slangc_blob_release(diag);
    CHECK(strstr(slangc_blob_cstr(glsl), "#version") != NULL, "GLSL contains #version");
    printf("[OK] GLSL compiled (%zu bytes)\n", slangc_blob_size(glsl));
    slangc_blob_release(glsl);

    SlangCBlob* wgsl = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_component_get_entry_point_code(linked, 0, 2, &wgsl, &diag)), "compile WGSL");
    slangc_blob_release(diag);
    CHECK(slangc_blob_size(wgsl) > 32, "WGSL non-empty");
    printf("[OK] WGSL compiled (%zu bytes)\n", slangc_blob_size(wgsl));
    slangc_blob_release(wgsl);

    /* Reflection + JSON */
    SlangCProgramLayout* layout = slangc_component_get_layout(linked, 0, NULL);
    CHECK(layout != NULL, "get program layout");
    uint32_t param_count = slangc_layout_get_parameter_count(layout);
    CHECK(param_count >= 3, "reflection should report ubo, albedoTex, linearSampler");
    for (uint32_t i = 0; i < param_count; ++i)
    {
        SlangCVarLayout* v = slangc_layout_get_parameter_by_index(layout, i);
        SlangCTypeLayout* tl = slangc_var_layout_get_type_layout(v);
        printf("     param[%u]: %-14s kind=%d binding=%u space=%u\n",
               i,
               slangc_var_layout_get_name(v),
               (int)slangc_type_layout_get_kind(tl),
               slangc_var_layout_get_binding_index(v),
               slangc_var_layout_get_binding_space(v));
    }

    SlangCBlob* ref_json = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_layout_to_json(layout, &ref_json)), "reflection toJson");
    CHECK(strstr(slangc_blob_cstr(ref_json), "fsMain") != NULL, "JSON contains fsMain");
    printf("[OK] Reflection JSON generated (%zu bytes)\n", slangc_blob_size(ref_json));
    slangc_blob_release(ref_json);

    /* Entry-point hash */
    SlangCBlob* hash = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_component_get_entry_point_hash(linked, 0, 0, &hash)), "entry point hash");
    CHECK(slangc_blob_size(hash) > 0, "hash non-empty");
    printf("[OK] Entry-point hash (%zu bytes)\n", slangc_blob_size(hash));
    slangc_blob_release(hash);

    /* ---------------------------------------------------------------------
     * Test 2: Precompiled IR Serialize & Reload (Hot-Reload workflow)
     * --------------------------------------------------------------------- */
    SlangCBlob* ir_blob = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_module_serialize(mod, &ir_blob)), "serialize module IR");
    CHECK(slangc_blob_size(ir_blob) > 0, "IR blob non-empty");
    printf("[OK] Serialized module IR (%zu bytes)\n", slangc_blob_size(ir_blob));

    SlangCSession* session2 = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_session_create(global, &sdesc, &session2)), "create session2");
    SlangCModule* reloaded = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_session_load_module_from_ir_blob(
              session2, "test_pbr", "virtual/test_pbr.slang",
              slangc_blob_data(ir_blob), slangc_blob_size(ir_blob),
              &reloaded, &diag)),
          "reload module from IR blob");
    slangc_blob_release(diag);
    CHECK(reloaded != NULL, "reloaded module non-null");
    printf("[OK] Reloaded module '%s' from precompiled IR\n", slangc_module_get_name(reloaded));
    slangc_module_release(reloaded);
    slangc_session_release(session2);
    slangc_blob_release(ir_blob);

    slangc_component_release(linked);
    slangc_component_release(composite);
    slangc_component_release(ep_comp);
    slangc_component_release(mod_comp);
    slangc_entry_point_release(ep);
    slangc_module_release(mod);
    slangc_session_release(session);

    /* ---------------------------------------------------------------------
     * Test 3: One-Shot Quick Compile Helper
     * --------------------------------------------------------------------- */
    SlangCQuickCompileDesc qdesc;
    memset(&qdesc, 0, sizeof(qdesc));
    qdesc.source_code =
        "[numthreads(8, 8, 1)]\n"
        "void csMain(uint3 tid : SV_DispatchThreadID, RWStructuredBuffer<float> outBuf) {\n"
        "    outBuf[tid.x] = float(tid.x) * 2.0;\n"
        "}\n";
    qdesc.virtual_path = "quick.slang";
    qdesc.entry_point = "csMain";
    qdesc.stage = SLANGC_STAGE_COMPUTE;
    qdesc.target_format = SLANGC_TARGET_GLSL;
    qdesc.profile = "glsl_450";

    SlangCBlob* qcode = NULL;
    SlangCBlob* qjson = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_compile_quick(global, &qdesc, &qcode, &qjson, &diag)), "quick compile");
    slangc_blob_release(diag);
    CHECK(slangc_blob_size(qcode) > 32 && slangc_blob_size(qjson) > 32, "quick compile outputs non-empty");
    printf("[OK] Quick compile GLSL (%zu bytes) + JSON (%zu bytes)\n",
           slangc_blob_size(qcode), slangc_blob_size(qjson));
    slangc_blob_release(qcode);
    slangc_blob_release(qjson);

    /* ---------------------------------------------------------------------
     * Test 4: Slang Host VM Bytecode Compilation & Execution
     * --------------------------------------------------------------------- */
    SlangCTargetDesc vm_target;
    memset(&vm_target, 0, sizeof(vm_target));
    vm_target.format = SLANGC_TARGET_HOST_VM;

    SlangCSessionDesc vm_sdesc;
    memset(&vm_sdesc, 0, sizeof(vm_sdesc));
    vm_sdesc.targets = &vm_target;
    vm_sdesc.target_count = 1;

    SlangCSession* vm_sess = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_session_create(global, &vm_sdesc, &vm_sess)), "create VM session");

    const char* vm_src =
        "[shader(\"dispatch\")]\n"
        "int addNumbers(uniform int a, uniform int b) { return a + b * 10; }\n";

    SlangCModule* vm_mod = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_session_load_module_from_source_string(
              vm_sess, "vm_math", "vm_math.slang", vm_src, &vm_mod, &diag)),
          "load VM module");
    slangc_blob_release(diag);

    SlangCComponentType* vm_mc = slangc_module_as_component(vm_mod);
    SlangCComponentType* vm_linked = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_component_link(vm_mc, &vm_linked, &diag)), "link VM module");
    slangc_blob_release(diag);

    SlangCBlob* vm_bc = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_component_get_target_code(vm_linked, 0, &vm_bc, &diag)), "get VM bytecode");
    slangc_blob_release(diag);

    SlangCByteCodeRunner* vm = NULL;
    CHECK(SLANGC_SUCCEEDED(slangc_vm_create(&vm)), "create VM runner");
    CHECK(SLANGC_SUCCEEDED(slangc_vm_load_module(vm, slangc_blob_data(vm_bc), slangc_blob_size(vm_bc))), "load VM bytecode");

    int32_t fn_idx = slangc_vm_find_function_by_name(vm, "addNumbers");
    CHECK(fn_idx >= 0, "find addNumbers in VM");
    CHECK(SLANGC_SUCCEEDED(slangc_vm_select_function_by_index(vm, (uint32_t)fn_idx)), "select addNumbers");

    struct { int32_t a; int32_t b; } vm_args = { 7, 4 };
    CHECK(SLANGC_SUCCEEDED(slangc_vm_execute(vm, &vm_args, sizeof(vm_args))), "execute addNumbers");

    size_t ret_sz = 0;
    const int32_t* ret_val = (const int32_t*)slangc_vm_get_return_value(vm, &ret_sz);
    CHECK(ret_val != NULL && ret_sz >= sizeof(int32_t) && *ret_val == 47, "VM addNumbers(7, 4) == 47");
    printf("[OK] Slang Host VM executed addNumbers(7, 4) = %d\n", *ret_val);

    slangc_vm_release(vm);
    slangc_blob_release(vm_bc);
    slangc_component_release(vm_linked);
    slangc_component_release(vm_mc);
    slangc_module_release(vm_mod);
    slangc_session_release(vm_sess);

    slangc_global_session_release(global);
    printf("=== ALL C11 TESTS PASSED ===\n");
    return 0;
}
