/**
 * @file slang-c.h
 * @brief Full C-ABI Universal Engine Bridge for the Slang Shader Compiler.
 *
 * Pure C99/C11 compatible API with opaque handles, covering:
 *   1. Core Compiler (GlobalSession, Session, Module, EntryPoint, Composition, Linking, Specialization, Multi-target codegen)
 *   2. Full Reflection (ProgramLayout, EntryPointLayout, VarLayout, TypeLayout, JSON export)
 *   3. Engine Hooks (Custom VFS/FileSystem callbacks for PAK/VPK/WAD archives, Diagnostics callback)
 *   4. Precompiled IR & Hot-Reload (Serialize/Load IR blobs, dependency tracking, up-to-date checks, entry-point hashing)
 *   5. Slang VM Bytecode Runner (Load bytecode, find/select/execute functions, print callback, disassembly)
 *
 * Designed to connect seamlessly to any engine (C, C++, C#, Rust, Python, Lua, etc.)
 * via a single shared or static library without C++ ABI or COM boilerplate.
 */

#ifndef SLANG_C_API_H
#define SLANG_C_API_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Export / Import Macros
 * ========================================================================= */
#if defined(_WIN32) || defined(__CYGWIN__)
    #if defined(SLANG_C_API_STATIC)
        #define SLANGC_API
    #elif defined(SLANG_C_API_EXPORT)
        #define SLANGC_API __declspec(dllexport)
    #else
        #define SLANGC_API __declspec(dllimport)
    #endif
#else
    #if defined(SLANG_C_API_EXPORT) && defined(__GNUC__) && __GNUC__ >= 4
        #define SLANGC_API __attribute__((visibility("default")))
    #else
        #define SLANGC_API
    #endif
#endif

#define SLANGC_API_VERSION_MAJOR 1
#define SLANGC_API_VERSION_MINOR 0
#define SLANGC_API_VERSION_PATCH 0

/* =========================================================================
 * Result Codes
 * ========================================================================= */
typedef int32_t SlangCResult;

#define SLANGC_OK                   ((SlangCResult)0)
#define SLANGC_FAIL                 ((SlangCResult)-1)
#define SLANGC_E_INVALID_ARG        ((SlangCResult)-2)
#define SLANGC_E_NOT_FOUND          ((SlangCResult)-3)
#define SLANGC_E_NOT_IMPLEMENTED    ((SlangCResult)-4)
#define SLANGC_E_OUT_OF_MEMORY      ((SlangCResult)-5)
#define SLANGC_E_BUFFER_TOO_SMALL   ((SlangCResult)-6)
#define SLANGC_E_INTERNAL           ((SlangCResult)-7)

#define SLANGC_SUCCEEDED(res) ((res) >= 0)
#define SLANGC_FAILED(res)    ((res) < 0)

/* =========================================================================
 * Opaque Handles
 * ========================================================================= */
typedef struct SlangCBlob             SlangCBlob;
typedef struct SlangCGlobalSession    SlangCGlobalSession;
typedef struct SlangCSession          SlangCSession;
typedef struct SlangCModule           SlangCModule;
typedef struct SlangCEntryPoint       SlangCEntryPoint;
typedef struct SlangCComponentType    SlangCComponentType;
typedef struct SlangCTypeConformance  SlangCTypeConformance;
typedef struct SlangCByteCodeRunner   SlangCByteCodeRunner;

/* Non-owning reflection handles (valid for the lifetime of the parent Session/ComponentType) */
typedef struct SlangCProgramLayout    SlangCProgramLayout;
typedef struct SlangCEntryPointLayout SlangCEntryPointLayout;
typedef struct SlangCVarLayout        SlangCVarLayout;
typedef struct SlangCTypeLayout       SlangCTypeLayout;
typedef struct SlangCType             SlangCType;

/* =========================================================================
 * Enums
 * ========================================================================= */
typedef enum SlangCTargetFormat
{
    SLANGC_TARGET_UNKNOWN = 0,
    SLANGC_TARGET_NONE,
    SLANGC_TARGET_GLSL,
    SLANGC_TARGET_HLSL,
    SLANGC_TARGET_SPIRV,
    SLANGC_TARGET_SPIRV_ASM,
    SLANGC_TARGET_DXBC,
    SLANGC_TARGET_DXBC_ASM,
    SLANGC_TARGET_DXIL,
    SLANGC_TARGET_DXIL_ASM,
    SLANGC_TARGET_C_SOURCE,
    SLANGC_TARGET_CPP_SOURCE,
    SLANGC_TARGET_HOST_EXECUTABLE,
    SLANGC_TARGET_SHADER_SHARED_LIBRARY,
    SLANGC_TARGET_SHADER_HOST_CALLABLE,
    SLANGC_TARGET_CUDA_SOURCE,
    SLANGC_TARGET_PTX,
    SLANGC_TARGET_METAL,
    SLANGC_TARGET_METAL_LIB,
    SLANGC_TARGET_METAL_LIB_ASM,
    SLANGC_TARGET_WGSL,
    SLANGC_TARGET_WGSL_SPIRV_ASM,
    SLANGC_TARGET_WGSL_SPIRV,
    SLANGC_TARGET_HOST_VM
} SlangCTargetFormat;

typedef enum SlangCStage
{
    SLANGC_STAGE_NONE = 0,
    SLANGC_STAGE_VERTEX,
    SLANGC_STAGE_HULL,
    SLANGC_STAGE_DOMAIN,
    SLANGC_STAGE_GEOMETRY,
    SLANGC_STAGE_FRAGMENT,
    SLANGC_STAGE_COMPUTE,
    SLANGC_STAGE_RAY_GENERATION,
    SLANGC_STAGE_INTERSECTION,
    SLANGC_STAGE_ANY_HIT,
    SLANGC_STAGE_CLOSEST_HIT,
    SLANGC_STAGE_MISS,
    SLANGC_STAGE_CALLABLE,
    SLANGC_STAGE_MESH,
    SLANGC_STAGE_AMPLIFICATION,
    SLANGC_STAGE_DISPATCH
} SlangCStage;

typedef enum SlangCMatrixLayout
{
    SLANGC_MATRIX_LAYOUT_UNKNOWN = 0,
    SLANGC_MATRIX_LAYOUT_ROW_MAJOR = 1,
    SLANGC_MATRIX_LAYOUT_COLUMN_MAJOR = 2
} SlangCMatrixLayout;

typedef enum SlangCFloatingPointMode
{
    SLANGC_FP_MODE_DEFAULT = 0,
    SLANGC_FP_MODE_FAST = 1,
    SLANGC_FP_MODE_PRECISE = 2
} SlangCFloatingPointMode;

typedef enum SlangCLineDirectiveMode
{
    SLANGC_LINE_DIRECTIVE_DEFAULT = 0,
    SLANGC_LINE_DIRECTIVE_NONE = 1,
    SLANGC_LINE_DIRECTIVE_STANDARD = 2,
    SLANGC_LINE_DIRECTIVE_GLSL = 3,
    SLANGC_LINE_DIRECTIVE_SOURCE_MAP = 4
} SlangCLineDirectiveMode;

typedef enum SlangCOptimizationLevel
{
    SLANGC_OPT_NONE = 0,
    SLANGC_OPT_DEFAULT = 1,
    SLANGC_OPT_HIGH = 2,
    SLANGC_OPT_MAXIMAL = 3
} SlangCOptimizationLevel;

typedef enum SlangCDebugInfoLevel
{
    SLANGC_DEBUG_INFO_NONE = 0,
    SLANGC_DEBUG_INFO_MINIMAL = 1,
    SLANGC_DEBUG_INFO_STANDARD = 2,
    SLANGC_DEBUG_INFO_MAXIMAL = 3
} SlangCDebugInfoLevel;

typedef enum SlangCSourceLanguage
{
    SLANGC_SOURCE_LANG_UNKNOWN = 0,
    SLANGC_SOURCE_LANG_SLANG,
    SLANGC_SOURCE_LANG_HLSL,
    SLANGC_SOURCE_LANG_GLSL,
    SLANGC_SOURCE_LANG_C,
    SLANGC_SOURCE_LANG_CPP,
    SLANGC_SOURCE_LANG_CUDA,
    SLANGC_SOURCE_LANG_METAL,
    SLANGC_SOURCE_LANG_WGSL
} SlangCSourceLanguage;

typedef enum SlangCPassThrough
{
    SLANGC_PASS_THROUGH_NONE = 0,
    SLANGC_PASS_THROUGH_FXC,
    SLANGC_PASS_THROUGH_DXC,
    SLANGC_PASS_THROUGH_GLSLANG,
    SLANGC_PASS_THROUGH_SPIRV_DIS,
    SLANGC_PASS_THROUGH_CLANG,
    SLANGC_PASS_THROUGH_VISUAL_STUDIO,
    SLANGC_PASS_THROUGH_GCC,
    SLANGC_PASS_THROUGH_NVRTC,
    SLANGC_PASS_THROUGH_LLVM,
    SLANGC_PASS_THROUGH_SPIRV_OPT,
    SLANGC_PASS_THROUGH_METAL,
    SLANGC_PASS_THROUGH_TINT
} SlangCPassThrough;

typedef enum SlangCTypeKind
{
    SLANGC_TYPE_KIND_NONE = 0,
    SLANGC_TYPE_KIND_STRUCT,
    SLANGC_TYPE_KIND_ARRAY,
    SLANGC_TYPE_KIND_MATRIX,
    SLANGC_TYPE_KIND_VECTOR,
    SLANGC_TYPE_KIND_SCALAR,
    SLANGC_TYPE_KIND_CONSTANT_BUFFER,
    SLANGC_TYPE_KIND_RESOURCE,
    SLANGC_TYPE_KIND_SAMPLER_STATE,
    SLANGC_TYPE_KIND_TEXTURE_BUFFER,
    SLANGC_TYPE_KIND_SHADER_STORAGE_BUFFER,
    SLANGC_TYPE_KIND_PARAMETER_BLOCK,
    SLANGC_TYPE_KIND_GENERIC_TYPE_PARAMETER,
    SLANGC_TYPE_KIND_INTERFACE,
    SLANGC_TYPE_KIND_OUTPUT_STREAM,
    SLANGC_TYPE_KIND_MESH_OUTPUT,
    SLANGC_TYPE_KIND_SPECIALIZED,
    SLANGC_TYPE_KIND_FEEDBACK,
    SLANGC_TYPE_KIND_POINTER,
    SLANGC_TYPE_KIND_DYNAMIC_RESOURCE
} SlangCTypeKind;

typedef enum SlangCScalarType
{
    SLANGC_SCALAR_NONE = 0,
    SLANGC_SCALAR_VOID,
    SLANGC_SCALAR_BOOL,
    SLANGC_SCALAR_INT32,
    SLANGC_SCALAR_UINT32,
    SLANGC_SCALAR_INT64,
    SLANGC_SCALAR_UINT64,
    SLANGC_SCALAR_FLOAT16,
    SLANGC_SCALAR_FLOAT32,
    SLANGC_SCALAR_FLOAT64,
    SLANGC_SCALAR_INT8,
    SLANGC_SCALAR_UINT8,
    SLANGC_SCALAR_INT16,
    SLANGC_SCALAR_UINT16
} SlangCScalarType;

typedef enum SlangCParameterCategory
{
    SLANGC_PARAM_NONE = 0,
    SLANGC_PARAM_MIXED,
    SLANGC_PARAM_CONSTANT_BUFFER,
    SLANGC_PARAM_SHADER_RESOURCE,
    SLANGC_PARAM_UNORDERED_ACCESS,
    SLANGC_PARAM_VARYING_INPUT,
    SLANGC_PARAM_VARYING_OUTPUT,
    SLANGC_PARAM_SAMPLER_STATE,
    SLANGC_PARAM_UNIFORM,
    SLANGC_PARAM_DESCRIPTOR_TABLE_SLOT,
    SLANGC_PARAM_SPECIALIZATION_CONSTANT,
    SLANGC_PARAM_PUSH_CONSTANT_BUFFER,
    SLANGC_PARAM_REGISTER_SPACE,
    SLANGC_PARAM_GENERIC,
    SLANGC_PARAM_RAY_PAYLOAD,
    SLANGC_PARAM_HIT_ATTRIBUTES,
    SLANGC_PARAM_CALLABLE_PAYLOAD,
    SLANGC_PARAM_SHADER_RECORD,
    SLANGC_PARAM_EXISTENTIAL_TYPE_PARAM,
    SLANGC_PARAM_EXISTENTIAL_OBJECT_PARAM,
    SLANGC_PARAM_SUB_ELEMENT_REGISTER_SPACE,
    SLANGC_PARAM_INPUT_ATTACHMENT_INDEX,
    SLANGC_PARAM_METAL_ARGUMENT_BUFFER_ELEMENT,
    SLANGC_PARAM_METAL_ATTRIBUTE,
    SLANGC_PARAM_METAL_PAYLOAD
} SlangCParameterCategory;

typedef enum SlangCResourceShape
{
    SLANGC_RESOURCE_NONE = 0,
    SLANGC_RESOURCE_TEXTURE_1D = 1,
    SLANGC_RESOURCE_TEXTURE_2D = 2,
    SLANGC_RESOURCE_TEXTURE_3D = 3,
    SLANGC_RESOURCE_TEXTURE_CUBE = 4,
    SLANGC_RESOURCE_TEXTURE_BUFFER = 5,
    SLANGC_RESOURCE_STRUCTURED_BUFFER = 6,
    SLANGC_RESOURCE_BYTE_ADDRESS_BUFFER = 7,
    SLANGC_RESOURCE_UNKNOWN = 8,
    SLANGC_RESOURCE_ACCELERATION_STRUCTURE = 9,
    SLANGC_RESOURCE_TEXTURE_SUBPASS = 10,
    SLANGC_RESOURCE_BASE_SHAPE_MASK = 0x0F,
    SLANGC_RESOURCE_FEEDBACK_FLAG = 0x10,
    SLANGC_RESOURCE_ARRAY_FLAG = 0x40,
    SLANGC_RESOURCE_MULTISAMPLE_FLAG = 0x80,
    SLANGC_RESOURCE_COMBINED_FLAG = 0x20
} SlangCResourceShape;

typedef enum SlangCResourceAccess
{
    SLANGC_RESOURCE_ACCESS_NONE = 0,
    SLANGC_RESOURCE_ACCESS_READ,
    SLANGC_RESOURCE_ACCESS_READ_WRITE,
    SLANGC_RESOURCE_ACCESS_RASTER_ORDERED,
    SLANGC_RESOURCE_ACCESS_APPEND,
    SLANGC_RESOURCE_ACCESS_CONSUME,
    SLANGC_RESOURCE_ACCESS_WRITE,
    SLANGC_RESOURCE_ACCESS_FEEDBACK
} SlangCResourceAccess;

typedef enum SlangCBindingType
{
    SLANGC_BINDING_UNKNOWN = 0,
    SLANGC_BINDING_SAMPLER,
    SLANGC_BINDING_TEXTURE,
    SLANGC_BINDING_CONSTANT_BUFFER,
    SLANGC_BINDING_PARAMETER_BLOCK,
    SLANGC_BINDING_TYPED_BUFFER,
    SLANGC_BINDING_RAW_BUFFER,
    SLANGC_BINDING_COMBINED_TEXTURE_SAMPLER,
    SLANGC_BINDING_INPUT_RENDER_TARGET,
    SLANGC_BINDING_INLINE_UNIFORM_DATA,
    SLANGC_BINDING_RAY_TRACING_ACCELERATION_STRUCTURE,
    SLANGC_BINDING_VARYING_INPUT,
    SLANGC_BINDING_VARYING_OUTPUT,
    SLANGC_BINDING_EXISTENTIAL_VALUE,
    SLANGC_BINDING_PUSH_CONSTANT,
    SLANGC_BINDING_MUTABLE_FLAG = 0x100,
    SLANGC_BINDING_MUTABLE_TETURE = SLANGC_BINDING_TEXTURE | SLANGC_BINDING_MUTABLE_FLAG,
    SLANGC_BINDING_MUTABLE_TYPED_BUFFER = SLANGC_BINDING_TYPED_BUFFER | SLANGC_BINDING_MUTABLE_FLAG,
    SLANGC_BINDING_MUTABLE_RAW_BUFFER = SLANGC_BINDING_RAW_BUFFER | SLANGC_BINDING_MUTABLE_FLAG
} SlangCBindingType;

typedef enum SlangCSpecializationArgKind
{
    SLANGC_SPEC_ARG_UNKNOWN = 0,
    SLANGC_SPEC_ARG_TYPE = 1,
    SLANGC_SPEC_ARG_EXPR = 2
} SlangCSpecializationArgKind;

/* =========================================================================
 * Callbacks & Descriptor Structs
 * ========================================================================= */

/** Diagnostic callback invoked whenever a Slang API call produces warnings or errors. */
typedef void (*SlangCDiagnosticCallback)(const char* message, void* user_data);

/**
 * Custom Engine VFS / FileSystem callbacks (e.g., Xash3D PAK/WAD, Source VPK, Zip).
 *
 * load_file:
 *   Must allocate or provide file bytes via *out_data and *out_size.
 *   Return SLANGC_OK on success, SLANGC_E_NOT_FOUND if file does not exist.
 *   If free_buffer is non-NULL, SlangC calls free_buffer(*out_data, user_data)
 *   after copying the bytes into an internal Slang blob.
 */
typedef struct SlangCFileSystemCallbacks
{
    SlangCResult (*load_file)(
        const char* path,
        void** out_data,
        size_t* out_size,
        void* user_data);

    void (*free_buffer)(void* data, void* user_data);

    /** Optional: return a canonical/unique path string in out_buf (for #pragma once & caching).
     *  Return SLANGC_OK if handled, or negative to use default normalization. */
    SlangCResult (*get_unique_identity)(
        const char* path,
        char* out_buf,
        size_t out_buf_size,
        void* user_data);

    /** If true, falls back to OS filesystem when load_file returns SLANGC_E_NOT_FOUND. */
    bool fallback_to_os_fs;

    void* user_data;
} SlangCFileSystemCallbacks;

typedef struct SlangCPreprocessorMacro
{
    const char* name;
    const char* value;
} SlangCPreprocessorMacro;

typedef struct SlangCTargetDesc
{
    SlangCTargetFormat      format;
    const char*             profile;            /**< e.g. "glsl_450", "spirv_1_5", "sm_6_0", "metal_2_4", NULL for default */
    SlangCFloatingPointMode fp_mode;
    SlangCLineDirectiveMode line_directive_mode;
    SlangCOptimizationLevel optimization_level;
    SlangCDebugInfoLevel    debug_info_level;
    bool                    force_glsl_scalar_layout;
    bool                    emit_spirv_directly; /**< Default true when target is SPIR-V */
} SlangCTargetDesc;

typedef struct SlangCSessionDesc
{
    const SlangCTargetDesc*         targets;
    size_t                          target_count;
    const char* const*              search_paths;
    size_t                          search_path_count;
    const SlangCPreprocessorMacro*  macros;
    size_t                          macro_count;
    SlangCMatrixLayout              default_matrix_layout;
    bool                            allow_glsl_syntax;
    bool                            skip_spirv_validation;
    const SlangCFileSystemCallbacks* file_system;       /**< Optional custom VFS */
    SlangCDiagnosticCallback        diagnostic_callback; /**< Optional log callback */
    void*                           diagnostic_user_data;
} SlangCSessionDesc;

typedef struct SlangCSpecializationArg
{
    SlangCSpecializationArgKind kind;
    SlangCType*                 type; /**< Used when kind == SLANGC_SPEC_ARG_TYPE */
    const char*                 expr; /**< Used when kind == SLANGC_SPEC_ARG_EXPR */
} SlangCSpecializationArg;

typedef struct SlangCVMFuncInfo
{
    uint32_t parameter_count;
    uint32_t return_value_size;
} SlangCVMFuncInfo;

typedef void (*SlangCVMPrintCallback)(const char* message, void* user_data);

/* =========================================================================
 * 0. Blob & Global Utilities
 * ========================================================================= */
SLANGC_API SlangCBlob*  slangc_blob_create(const void* data, size_t size);
SLANGC_API const void*  slangc_blob_data(const SlangCBlob* blob);
SLANGC_API size_t       slangc_blob_size(const SlangCBlob* blob);
SLANGC_API const char*  slangc_blob_cstr(const SlangCBlob* blob); /**< Convenience for text/diagnostics blobs */
SLANGC_API void         slangc_blob_release(SlangCBlob* blob);

SLANGC_API void         slangc_shutdown(void);
SLANGC_API const char*  slangc_get_last_internal_error(void);
SLANGC_API void         slangc_get_api_version(int* major, int* minor, int* patch);

/* =========================================================================
 * 1. Global Session
 * ========================================================================= */
SLANGC_API SlangCResult slangc_global_session_create(
    bool enable_glsl,
    SlangCGlobalSession** out_global);

SLANGC_API void         slangc_global_session_release(SlangCGlobalSession* global);

SLANGC_API const char*  slangc_global_session_get_build_tag(SlangCGlobalSession* global);
SLANGC_API int32_t      slangc_global_session_find_profile(SlangCGlobalSession* global, const char* name);
SLANGC_API int32_t      slangc_global_session_find_capability(SlangCGlobalSession* global, const char* name);

SLANGC_API SlangCResult slangc_global_session_check_target_support(
    SlangCGlobalSession* global,
    SlangCTargetFormat target);

SLANGC_API void         slangc_global_session_set_downstream_compiler_path(
    SlangCGlobalSession* global,
    SlangCPassThrough pass_through,
    const char* path);

SLANGC_API void         slangc_global_session_set_language_prelude(
    SlangCGlobalSession* global,
    SlangCSourceLanguage language,
    const char* prelude_text);

SLANGC_API SlangCResult slangc_global_session_get_language_prelude(
    SlangCGlobalSession* global,
    SlangCSourceLanguage language,
    SlangCBlob** out_prelude);

/* =========================================================================
 * 2. Session & Module Loading
 * ========================================================================= */
SLANGC_API SlangCResult slangc_session_create(
    SlangCGlobalSession* global,
    const SlangCSessionDesc* desc,
    SlangCSession** out_session);

/** Create a session by parsing standard slangc CLI arguments (e.g. "-target", "spirv", "-O3"). */
SLANGC_API SlangCResult slangc_session_create_from_cli(
    SlangCGlobalSession* global,
    int argc,
    const char* const* argv,
    const SlangCFileSystemCallbacks* optional_vfs,
    SlangCSession** out_session);

SLANGC_API void         slangc_session_release(SlangCSession* session);

SLANGC_API SlangCResult slangc_session_load_module(
    SlangCSession* session,
    const char* module_name,
    SlangCModule** out_module,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_session_load_module_from_source(
    SlangCSession* session,
    const char* module_name,
    const char* path,
    const void* source_data,
    size_t source_size,
    SlangCModule** out_module,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_session_load_module_from_source_string(
    SlangCSession* session,
    const char* module_name,
    const char* path,
    const char* source_str,
    SlangCModule** out_module,
    SlangCBlob** out_diagnostics);

SLANGC_API size_t        slangc_session_get_loaded_module_count(SlangCSession* session);
SLANGC_API SlangCModule* slangc_session_get_loaded_module(SlangCSession* session, size_t index);

/* =========================================================================
 * 3. Precompiled IR & Hot-Reload
 * ========================================================================= */
SLANGC_API SlangCResult slangc_module_serialize(
    SlangCModule* module,
    SlangCBlob** out_ir_blob);

SLANGC_API SlangCResult slangc_module_write_to_file(
    SlangCModule* module,
    const char* file_path);

SLANGC_API SlangCResult slangc_session_load_module_from_ir_blob(
    SlangCSession* session,
    const char* module_name,
    const char* path,
    const void* ir_data,
    size_t ir_size,
    SlangCModule** out_module,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_session_load_module_info_from_ir_blob(
    SlangCSession* session,
    const void* ir_data,
    size_t ir_size,
    int64_t* out_module_version,
    const char** out_compiler_version,
    const char** out_module_name);

SLANGC_API bool slangc_session_is_binary_module_up_to_date(
    SlangCSession* session,
    const char* module_path,
    const void* ir_data,
    size_t ir_size);

/* =========================================================================
 * 4. Module Inspection, EntryPoints, Composition, Linking & Specialization
 * ========================================================================= */
SLANGC_API void                 slangc_module_release(SlangCModule* module);
SLANGC_API const char*          slangc_module_get_name(SlangCModule* module);
SLANGC_API const char*          slangc_module_get_file_path(SlangCModule* module);
SLANGC_API const char*          slangc_module_get_unique_identity(SlangCModule* module);
SLANGC_API int32_t              slangc_module_get_dependency_file_count(SlangCModule* module);
SLANGC_API const char*          slangc_module_get_dependency_file_path(SlangCModule* module, int32_t index);
SLANGC_API SlangCResult         slangc_module_disassemble(SlangCModule* module, SlangCBlob** out_text);
SLANGC_API SlangCComponentType* slangc_module_as_component(SlangCModule* module); /**< Borrowed/retained: call slangc_component_release */

SLANGC_API int32_t      slangc_module_get_defined_entry_point_count(SlangCModule* module);
SLANGC_API SlangCResult slangc_module_get_defined_entry_point(
    SlangCModule* module,
    int32_t index,
    SlangCEntryPoint** out_entry_point);

SLANGC_API SlangCResult slangc_module_find_entry_point_by_name(
    SlangCModule* module,
    const char* name,
    SlangCEntryPoint** out_entry_point);

SLANGC_API SlangCResult slangc_module_find_and_check_entry_point(
    SlangCModule* module,
    const char* name,
    SlangCStage stage,
    SlangCEntryPoint** out_entry_point,
    SlangCBlob** out_diagnostics);

SLANGC_API void                 slangc_entry_point_release(SlangCEntryPoint* entry_point);
SLANGC_API SlangCComponentType* slangc_entry_point_as_component(SlangCEntryPoint* entry_point);

SLANGC_API SlangCResult slangc_session_create_composite(
    SlangCSession* session,
    SlangCComponentType* const* components,
    size_t component_count,
    SlangCComponentType** out_composite,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_session_create_type_conformance(
    SlangCSession* session,
    SlangCType* type,
    SlangCType* interface_type,
    int64_t conformance_id_override,
    SlangCTypeConformance** out_conformance,
    SlangCBlob** out_diagnostics);

SLANGC_API void                 slangc_type_conformance_release(SlangCTypeConformance* conformance);
SLANGC_API SlangCComponentType* slangc_type_conformance_as_component(SlangCTypeConformance* conformance);

SLANGC_API void         slangc_component_release(SlangCComponentType* component);
SLANGC_API int64_t      slangc_component_get_specialization_param_count(SlangCComponentType* component);

SLANGC_API SlangCResult slangc_component_specialize(
    SlangCComponentType* component,
    const SlangCSpecializationArg* args,
    size_t arg_count,
    SlangCComponentType** out_specialized,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_component_link(
    SlangCComponentType* component,
    SlangCComponentType** out_linked,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_component_rename_entry_point(
    SlangCComponentType* component,
    const char* new_name,
    SlangCComponentType** out_renamed);

SLANGC_API SlangCResult slangc_component_get_entry_point_code(
    SlangCComponentType* component,
    int64_t entry_point_index,
    int64_t target_index,
    SlangCBlob** out_code,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_component_get_target_code(
    SlangCComponentType* component,
    int64_t target_index,
    SlangCBlob** out_code,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_component_get_entry_point_hash(
    SlangCComponentType* component,
    int64_t entry_point_index,
    int64_t target_index,
    SlangCBlob** out_hash);

SLANGC_API SlangCResult slangc_component_is_parameter_location_used(
    SlangCComponentType* component,
    int64_t entry_point_index,
    int64_t target_index,
    SlangCParameterCategory category,
    size_t space_index,
    size_t register_index,
    bool* out_used,
    SlangCBlob** out_diagnostics);

/* =========================================================================
 * 5. Full Reflection API
 * ========================================================================= */
SLANGC_API SlangCProgramLayout* slangc_component_get_layout(
    SlangCComponentType* component,
    int64_t target_index,
    SlangCBlob** out_diagnostics);

SLANGC_API SlangCResult slangc_layout_to_json(
    SlangCProgramLayout* layout,
    SlangCBlob** out_json);

SLANGC_API uint32_t                slangc_layout_get_parameter_count(SlangCProgramLayout* layout);
SLANGC_API SlangCVarLayout*        slangc_layout_get_parameter_by_index(SlangCProgramLayout* layout, uint32_t index);
SLANGC_API uint64_t                slangc_layout_get_entry_point_count(SlangCProgramLayout* layout);
SLANGC_API SlangCEntryPointLayout* slangc_layout_get_entry_point_by_index(SlangCProgramLayout* layout, uint64_t index);
SLANGC_API SlangCEntryPointLayout* slangc_layout_find_entry_point_by_name(SlangCProgramLayout* layout, const char* name);
SLANGC_API SlangCType*             slangc_layout_find_type_by_name(SlangCProgramLayout* layout, const char* name);
SLANGC_API SlangCVarLayout*        slangc_layout_get_global_params_var_layout(SlangCProgramLayout* layout);
SLANGC_API SlangCTypeLayout*       slangc_layout_get_global_params_type_layout(SlangCProgramLayout* layout);
SLANGC_API int64_t                 slangc_layout_get_bindless_space_index(SlangCProgramLayout* layout);

/* EntryPointLayout */
SLANGC_API const char*      slangc_entry_layout_get_name(SlangCEntryPointLayout* ep);
SLANGC_API const char*      slangc_entry_layout_get_name_override(SlangCEntryPointLayout* ep);
SLANGC_API SlangCStage      slangc_entry_layout_get_stage(SlangCEntryPointLayout* ep);
SLANGC_API uint32_t         slangc_entry_layout_get_parameter_count(SlangCEntryPointLayout* ep);
SLANGC_API SlangCVarLayout* slangc_entry_layout_get_parameter_by_index(SlangCEntryPointLayout* ep, uint32_t index);
SLANGC_API SlangCVarLayout* slangc_entry_layout_get_var_layout(SlangCEntryPointLayout* ep);
SLANGC_API SlangCVarLayout* slangc_entry_layout_get_result_var_layout(SlangCEntryPointLayout* ep);
SLANGC_API void             slangc_entry_layout_get_compute_thread_group_size(
    SlangCEntryPointLayout* ep,
    uint64_t out_xyz[3]);
SLANGC_API bool             slangc_entry_layout_has_default_constant_buffer(SlangCEntryPointLayout* ep);

/* VarLayout */
SLANGC_API const char*             slangc_var_layout_get_name(SlangCVarLayout* var);
SLANGC_API SlangCTypeLayout*       slangc_var_layout_get_type_layout(SlangCVarLayout* var);
SLANGC_API SlangCParameterCategory slangc_var_layout_get_category(SlangCVarLayout* var);
SLANGC_API uint32_t                slangc_var_layout_get_category_count(SlangCVarLayout* var);
SLANGC_API SlangCParameterCategory slangc_var_layout_get_category_by_index(SlangCVarLayout* var, uint32_t index);
SLANGC_API size_t                  slangc_var_layout_get_offset(SlangCVarLayout* var, SlangCParameterCategory category);
SLANGC_API uint32_t                slangc_var_layout_get_binding_index(SlangCVarLayout* var);
SLANGC_API uint32_t                slangc_var_layout_get_binding_space(SlangCVarLayout* var);
SLANGC_API size_t                  slangc_var_layout_get_binding_space_for_category(SlangCVarLayout* var, SlangCParameterCategory category);
SLANGC_API const char*             slangc_var_layout_get_semantic_name(SlangCVarLayout* var);
SLANGC_API size_t                  slangc_var_layout_get_semantic_index(SlangCVarLayout* var);
SLANGC_API SlangCStage             slangc_var_layout_get_stage(SlangCVarLayout* var);

/* TypeLayout */
SLANGC_API const char*          slangc_type_layout_get_name(SlangCTypeLayout* type);
SLANGC_API SlangCTypeKind       slangc_type_layout_get_kind(SlangCTypeLayout* type);
SLANGC_API SlangCScalarType     slangc_type_layout_get_scalar_type(SlangCTypeLayout* type);
SLANGC_API uint32_t             slangc_type_layout_get_row_count(SlangCTypeLayout* type);
SLANGC_API uint32_t             slangc_type_layout_get_column_count(SlangCTypeLayout* type);
SLANGC_API SlangCResourceShape  slangc_type_layout_get_resource_shape(SlangCTypeLayout* type);
SLANGC_API SlangCResourceAccess slangc_type_layout_get_resource_access(SlangCTypeLayout* type);
SLANGC_API size_t               slangc_type_layout_get_size(SlangCTypeLayout* type, SlangCParameterCategory category);
SLANGC_API size_t               slangc_type_layout_get_stride(SlangCTypeLayout* type, SlangCParameterCategory category);
SLANGC_API int32_t              slangc_type_layout_get_alignment(SlangCTypeLayout* type, SlangCParameterCategory category);
SLANGC_API uint32_t             slangc_type_layout_get_field_count(SlangCTypeLayout* type);
SLANGC_API SlangCVarLayout*     slangc_type_layout_get_field_by_index(SlangCTypeLayout* type, uint32_t index);
SLANGC_API int64_t              slangc_type_layout_find_field_index_by_name(SlangCTypeLayout* type, const char* name);
SLANGC_API size_t               slangc_type_layout_get_element_count(SlangCTypeLayout* type);
SLANGC_API size_t               slangc_type_layout_get_element_stride(SlangCTypeLayout* type, SlangCParameterCategory category);
SLANGC_API SlangCTypeLayout*    slangc_type_layout_get_element_type_layout(SlangCTypeLayout* type);
SLANGC_API SlangCVarLayout*     slangc_type_layout_get_element_var_layout(SlangCTypeLayout* type);
SLANGC_API int64_t              slangc_type_layout_get_binding_range_count(SlangCTypeLayout* type);
SLANGC_API SlangCBindingType    slangc_type_layout_get_binding_range_type(SlangCTypeLayout* type, int64_t index);
SLANGC_API int64_t              slangc_type_layout_get_binding_range_binding_count(SlangCTypeLayout* type, int64_t index);
SLANGC_API int64_t              slangc_type_layout_get_descriptor_set_count(SlangCTypeLayout* type);
SLANGC_API SlangCType*          slangc_type_layout_get_type(SlangCTypeLayout* type);

/* =========================================================================
 * 6. Bytecode Runner / CPU Host VM Execution (slang-rt)
 * ========================================================================= */
SLANGC_API SlangCResult slangc_vm_create(SlangCByteCodeRunner** out_vm);
SLANGC_API void         slangc_vm_release(SlangCByteCodeRunner* vm);

SLANGC_API SlangCResult slangc_vm_load_module(
    SlangCByteCodeRunner* vm,
    const void* bytecode_data,
    size_t bytecode_size);

SLANGC_API int32_t      slangc_vm_find_function_by_name(SlangCByteCodeRunner* vm, const char* name);
SLANGC_API SlangCResult slangc_vm_select_function_by_index(SlangCByteCodeRunner* vm, uint32_t index);
SLANGC_API SlangCResult slangc_vm_get_function_info(
    SlangCByteCodeRunner* vm,
    uint32_t index,
    SlangCVMFuncInfo* out_info);

SLANGC_API SlangCResult slangc_vm_execute(
    SlangCByteCodeRunner* vm,
    void* arg_data,
    size_t arg_size);

SLANGC_API const void*  slangc_vm_get_return_value(SlangCByteCodeRunner* vm, size_t* out_size);
SLANGC_API void         slangc_vm_get_error_string(SlangCByteCodeRunner* vm, SlangCBlob** out_error);
SLANGC_API SlangCResult slangc_vm_set_print_callback(
    SlangCByteCodeRunner* vm,
    SlangCVMPrintCallback callback,
    void* user_data);

SLANGC_API SlangCResult slangc_vm_disassemble(
    const void* bytecode_data,
    size_t bytecode_size,
    SlangCBlob** out_disassembly);

/* =========================================================================
 * 7. High-Level One-Shot Convenience Helper
 * ========================================================================= */
typedef struct SlangCQuickCompileDesc
{
    const char*                     source_code;
    const char*                     virtual_path;       /**< e.g. "shader.slang" or "shader.hlsl" */
    const char*                     entry_point;        /**< e.g. "main" */
    SlangCStage                     stage;              /**< SLANGC_STAGE_NONE if [shader("...")] is in source */
    SlangCTargetFormat              target_format;
    const char*                     profile;            /**< Optional, NULL for default */
    SlangCMatrixLayout              matrix_layout;
    SlangCOptimizationLevel         optimization_level;
    const char* const*              search_paths;
    size_t                          search_path_count;
    const SlangCPreprocessorMacro*  macros;
    size_t                          macro_count;
    const SlangCFileSystemCallbacks* file_system;
    bool                            allow_glsl_syntax;
} SlangCQuickCompileDesc;

SLANGC_API SlangCResult slangc_compile_quick(
    SlangCGlobalSession* global,
    const SlangCQuickCompileDesc* desc,
    SlangCBlob** out_code,
    SlangCBlob** out_reflection_json,
    SlangCBlob** out_diagnostics);

#ifdef __cplusplus
}
#endif

#endif /* SLANG_C_API_H */
