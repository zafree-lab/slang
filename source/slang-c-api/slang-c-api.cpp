/**
 * @file slang-c-api.cpp
 * @brief Implementation of the Full C-ABI Universal Engine Bridge (slang-c.h).
 */

#define SLANG_C_API_EXPORT 1

#include "slang-c.h"
#include "slang.h"
#include "slang-com-ptr.h"

#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{

/* =========================================================================
 * Result & Enum Conversions
 * ========================================================================= */
SlangCResult toCResult(SlangResult res)
{
    if (SLANG_SUCCEEDED(res))
        return SLANGC_OK;
    if (res == SLANG_E_INVALID_ARG)
        return SLANGC_E_INVALID_ARG;
    if (res == SLANG_E_NOT_FOUND)
        return SLANGC_E_NOT_FOUND;
    if (res == SLANG_E_NOT_IMPLEMENTED)
        return SLANGC_E_NOT_IMPLEMENTED;
    if (res == SLANG_E_OUT_OF_MEMORY)
        return SLANGC_E_OUT_OF_MEMORY;
    if (res == SLANG_E_BUFFER_TOO_SMALL)
        return SLANGC_E_BUFFER_TOO_SMALL;
    if (res == SLANG_E_INTERNAL_FAIL)
        return SLANGC_E_INTERNAL;
    return SLANGC_FAIL;
}

SlangCompileTarget toSlangTarget(SlangCTargetFormat fmt)
{
    switch (fmt)
    {
    case SLANGC_TARGET_NONE:                  return SLANG_TARGET_NONE;
    case SLANGC_TARGET_GLSL:                  return SLANG_GLSL;
    case SLANGC_TARGET_HLSL:                  return SLANG_HLSL;
    case SLANGC_TARGET_SPIRV:                 return SLANG_SPIRV;
    case SLANGC_TARGET_SPIRV_ASM:             return SLANG_SPIRV_ASM;
    case SLANGC_TARGET_DXBC:                  return SLANG_DXBC;
    case SLANGC_TARGET_DXBC_ASM:              return SLANG_DXBC_ASM;
    case SLANGC_TARGET_DXIL:                  return SLANG_DXIL;
    case SLANGC_TARGET_DXIL_ASM:              return SLANG_DXIL_ASM;
    case SLANGC_TARGET_C_SOURCE:              return SLANG_C_SOURCE;
    case SLANGC_TARGET_CPP_SOURCE:            return SLANG_CPP_SOURCE;
    case SLANGC_TARGET_HOST_EXECUTABLE:       return SLANG_HOST_EXECUTABLE;
    case SLANGC_TARGET_SHADER_SHARED_LIBRARY: return SLANG_SHADER_SHARED_LIBRARY;
    case SLANGC_TARGET_SHADER_HOST_CALLABLE:  return SLANG_SHADER_HOST_CALLABLE;
    case SLANGC_TARGET_CUDA_SOURCE:           return SLANG_CUDA_SOURCE;
    case SLANGC_TARGET_PTX:                   return SLANG_PTX;
    case SLANGC_TARGET_METAL:                 return SLANG_METAL;
    case SLANGC_TARGET_METAL_LIB:             return SLANG_METAL_LIB;
    case SLANGC_TARGET_METAL_LIB_ASM:         return SLANG_METAL_LIB_ASM;
    case SLANGC_TARGET_WGSL:                  return SLANG_WGSL;
    case SLANGC_TARGET_WGSL_SPIRV_ASM:        return SLANG_WGSL_SPIRV_ASM;
    case SLANGC_TARGET_WGSL_SPIRV:            return SLANG_WGSL_SPIRV;
    case SLANGC_TARGET_HOST_VM:               return SLANG_HOST_VM;
    default:                                  return SLANG_TARGET_UNKNOWN;
    }
}

SlangStage toSlangStage(SlangCStage stage)
{
    switch (stage)
    {
    case SLANGC_STAGE_VERTEX:        return SLANG_STAGE_VERTEX;
    case SLANGC_STAGE_HULL:          return SLANG_STAGE_HULL;
    case SLANGC_STAGE_DOMAIN:        return SLANG_STAGE_DOMAIN;
    case SLANGC_STAGE_GEOMETRY:      return SLANG_STAGE_GEOMETRY;
    case SLANGC_STAGE_FRAGMENT:      return SLANG_STAGE_FRAGMENT;
    case SLANGC_STAGE_COMPUTE:       return SLANG_STAGE_COMPUTE;
    case SLANGC_STAGE_RAY_GENERATION:return SLANG_STAGE_RAY_GENERATION;
    case SLANGC_STAGE_INTERSECTION:  return SLANG_STAGE_INTERSECTION;
    case SLANGC_STAGE_ANY_HIT:       return SLANG_STAGE_ANY_HIT;
    case SLANGC_STAGE_CLOSEST_HIT:   return SLANG_STAGE_CLOSEST_HIT;
    case SLANGC_STAGE_MISS:          return SLANG_STAGE_MISS;
    case SLANGC_STAGE_CALLABLE:      return SLANG_STAGE_CALLABLE;
    case SLANGC_STAGE_MESH:          return SLANG_STAGE_MESH;
    case SLANGC_STAGE_AMPLIFICATION: return SLANG_STAGE_AMPLIFICATION;
    case SLANGC_STAGE_DISPATCH:      return SLANG_STAGE_DISPATCH;
    default:                         return SLANG_STAGE_NONE;
    }
}

SlangCStage fromSlangStage(SlangStage stage)
{
    switch (stage)
    {
    case SLANG_STAGE_VERTEX:         return SLANGC_STAGE_VERTEX;
    case SLANG_STAGE_HULL:           return SLANGC_STAGE_HULL;
    case SLANG_STAGE_DOMAIN:         return SLANGC_STAGE_DOMAIN;
    case SLANG_STAGE_GEOMETRY:       return SLANGC_STAGE_GEOMETRY;
    case SLANG_STAGE_FRAGMENT:       return SLANGC_STAGE_FRAGMENT;
    case SLANG_STAGE_COMPUTE:        return SLANGC_STAGE_COMPUTE;
    case SLANG_STAGE_RAY_GENERATION: return SLANGC_STAGE_RAY_GENERATION;
    case SLANG_STAGE_INTERSECTION:   return SLANGC_STAGE_INTERSECTION;
    case SLANG_STAGE_ANY_HIT:        return SLANGC_STAGE_ANY_HIT;
    case SLANG_STAGE_CLOSEST_HIT:    return SLANGC_STAGE_CLOSEST_HIT;
    case SLANG_STAGE_MISS:           return SLANGC_STAGE_MISS;
    case SLANG_STAGE_CALLABLE:       return SLANGC_STAGE_CALLABLE;
    case SLANG_STAGE_MESH:           return SLANGC_STAGE_MESH;
    case SLANG_STAGE_AMPLIFICATION:  return SLANGC_STAGE_AMPLIFICATION;
    case SLANG_STAGE_DISPATCH:       return SLANGC_STAGE_DISPATCH;
    default:                         return SLANGC_STAGE_NONE;
    }
}

SlangMatrixLayoutMode toSlangMatrixLayout(SlangCMatrixLayout m)
{
    switch (m)
    {
    case SLANGC_MATRIX_LAYOUT_ROW_MAJOR:    return SLANG_MATRIX_LAYOUT_ROW_MAJOR;
    case SLANGC_MATRIX_LAYOUT_COLUMN_MAJOR: return SLANG_MATRIX_LAYOUT_COLUMN_MAJOR;
    default:                                return SLANG_MATRIX_LAYOUT_ROW_MAJOR;
    }
}

SlangFloatingPointMode toSlangFPMode(SlangCFloatingPointMode m)
{
    switch (m)
    {
    case SLANGC_FP_MODE_FAST:    return SLANG_FLOATING_POINT_MODE_FAST;
    case SLANGC_FP_MODE_PRECISE: return SLANG_FLOATING_POINT_MODE_PRECISE;
    default:                     return SLANG_FLOATING_POINT_MODE_DEFAULT;
    }
}

SlangLineDirectiveMode toSlangLineDirectiveMode(SlangCLineDirectiveMode m)
{
    switch (m)
    {
    case SLANGC_LINE_DIRECTIVE_NONE:       return SLANG_LINE_DIRECTIVE_MODE_NONE;
    case SLANGC_LINE_DIRECTIVE_STANDARD:   return SLANG_LINE_DIRECTIVE_MODE_STANDARD;
    case SLANGC_LINE_DIRECTIVE_GLSL:       return SLANG_LINE_DIRECTIVE_MODE_GLSL;
    case SLANGC_LINE_DIRECTIVE_SOURCE_MAP: return SLANG_LINE_DIRECTIVE_MODE_SOURCE_MAP;
    default:                               return SLANG_LINE_DIRECTIVE_MODE_DEFAULT;
    }
}

SlangSourceLanguage toSlangSourceLanguage(SlangCSourceLanguage lang)
{
    switch (lang)
    {
    case SLANGC_SOURCE_LANG_SLANG: return SLANG_SOURCE_LANGUAGE_SLANG;
    case SLANGC_SOURCE_LANG_HLSL:  return SLANG_SOURCE_LANGUAGE_HLSL;
    case SLANGC_SOURCE_LANG_GLSL:  return SLANG_SOURCE_LANGUAGE_GLSL;
    case SLANGC_SOURCE_LANG_C:     return SLANG_SOURCE_LANGUAGE_C;
    case SLANGC_SOURCE_LANG_CPP:   return SLANG_SOURCE_LANGUAGE_CPP;
    case SLANGC_SOURCE_LANG_CUDA:  return SLANG_SOURCE_LANGUAGE_CUDA;
    case SLANGC_SOURCE_LANG_METAL: return SLANG_SOURCE_LANGUAGE_METAL;
    case SLANGC_SOURCE_LANG_WGSL:  return SLANG_SOURCE_LANGUAGE_WGSL;
    default:                       return SLANG_SOURCE_LANGUAGE_UNKNOWN;
    }
}

SlangPassThrough toSlangPassThrough(SlangCPassThrough pt)
{
    switch (pt)
    {
    case SLANGC_PASS_THROUGH_FXC:           return SLANG_PASS_THROUGH_FXC;
    case SLANGC_PASS_THROUGH_DXC:           return SLANG_PASS_THROUGH_DXC;
    case SLANGC_PASS_THROUGH_GLSLANG:       return SLANG_PASS_THROUGH_GLSLANG;
    case SLANGC_PASS_THROUGH_SPIRV_DIS:     return SLANG_PASS_THROUGH_SPIRV_DIS;
    case SLANGC_PASS_THROUGH_CLANG:         return SLANG_PASS_THROUGH_CLANG;
    case SLANGC_PASS_THROUGH_VISUAL_STUDIO: return SLANG_PASS_THROUGH_VISUAL_STUDIO;
    case SLANGC_PASS_THROUGH_GCC:           return SLANG_PASS_THROUGH_GCC;
    case SLANGC_PASS_THROUGH_NVRTC:         return SLANG_PASS_THROUGH_NVRTC;
    case SLANGC_PASS_THROUGH_LLVM:          return SLANG_PASS_THROUGH_LLVM;
    case SLANGC_PASS_THROUGH_SPIRV_OPT:     return SLANG_PASS_THROUGH_SPIRV_OPT;
    case SLANGC_PASS_THROUGH_METAL:         return SLANG_PASS_THROUGH_METAL;
    case SLANGC_PASS_THROUGH_TINT:          return SLANG_PASS_THROUGH_TINT;
    default:                                return SLANG_PASS_THROUGH_NONE;
    }
}

slang::ParameterCategory toSlangCategory(SlangCParameterCategory cat)
{
    return static_cast<slang::ParameterCategory>(cat);
}

SlangCParameterCategory fromSlangCategory(slang::ParameterCategory cat)
{
    return static_cast<SlangCParameterCategory>(cat);
}

/* =========================================================================
 * Custom VFS Bridge (ISlangFileSystemExt -> SlangCFileSystemCallbacks)
 * ========================================================================= */
class EngineVFSBridge final : public ISlangFileSystemExt
{
public:
    explicit EngineVFSBridge(const SlangCFileSystemCallbacks& cb)
        : m_cb(cb)
    {
    }

    SLANG_NO_THROW SlangResult SLANG_MCALL queryInterface(SlangUUID const& uuid, void** outObject) override
    {
        if (!outObject)
            return SLANG_E_INVALID_ARG;
        if (uuid == ISlangUnknown::getTypeGuid() ||
            uuid == ISlangCastable::getTypeGuid() ||
            uuid == ISlangFileSystem::getTypeGuid() ||
            uuid == ISlangFileSystemExt::getTypeGuid())
        {
            addRef();
            *outObject = static_cast<ISlangFileSystemExt*>(this);
            return SLANG_OK;
        }
        *outObject = nullptr;
        return SLANG_E_NO_INTERFACE;
    }

    SLANG_NO_THROW uint32_t SLANG_MCALL addRef() override
    {
        return ++m_refCount;
    }

    SLANG_NO_THROW uint32_t SLANG_MCALL release() override
    {
        uint32_t r = --m_refCount;
        if (r == 0)
            delete this;
        return r;
    }

    SLANG_NO_THROW void* SLANG_MCALL castAs(const SlangUUID& guid) override
    {
        if (guid == ISlangUnknown::getTypeGuid() ||
            guid == ISlangCastable::getTypeGuid() ||
            guid == ISlangFileSystem::getTypeGuid() ||
            guid == ISlangFileSystemExt::getTypeGuid())
        {
            return static_cast<ISlangFileSystemExt*>(this);
        }
        return nullptr;
    }

    SLANG_NO_THROW SlangResult SLANG_MCALL loadFile(char const* path, ISlangBlob** outBlob) override
    {
        if (!path || !outBlob)
            return SLANG_E_INVALID_ARG;
        *outBlob = nullptr;

        std::string norm = simplifyPath(path);
        {
            std::lock_guard<std::mutex> lock(m_cacheMutex);
            auto it = m_cache.find(norm);
            if (it != m_cache.end() && it->second)
            {
                it->second->addRef();
                *outBlob = it->second.get();
                return SLANG_OK;
            }
        }

        if (m_cb.load_file)
        {
            void* data = nullptr;
            size_t size = 0;
            SlangCResult cres = m_cb.load_file(norm.c_str(), &data, &size, m_cb.user_data);
            if (SLANGC_SUCCEEDED(cres))
            {
                ISlangBlob* blob = slang_createBlob(data, size);
                if (m_cb.free_buffer && data)
                    m_cb.free_buffer(data, m_cb.user_data);
                if (!blob)
                    return SLANG_E_OUT_OF_MEMORY;
                {
                    std::lock_guard<std::mutex> lock(m_cacheMutex);
                    m_cache[norm] = blob;
                }
                *outBlob = blob;
                return SLANG_OK;
            }
            if (cres != SLANGC_E_NOT_FOUND || !m_cb.fallback_to_os_fs)
                return SLANG_E_NOT_FOUND;
        }

        if (m_cb.fallback_to_os_fs)
        {
            std::ifstream f(path, std::ios::binary | std::ios::ate);
            if (!f.is_open())
                return SLANG_E_NOT_FOUND;
            auto sz = f.tellg();
            if (sz < 0)
                return SLANG_FAIL;
            f.seekg(0, std::ios::beg);
            std::vector<char> buf(static_cast<size_t>(sz));
            if (sz > 0 && !f.read(buf.data(), sz))
                return SLANG_FAIL;
            ISlangBlob* blob = slang_createBlob(buf.data(), buf.size());
            if (!blob)
                return SLANG_E_OUT_OF_MEMORY;
            {
                std::lock_guard<std::mutex> lock(m_cacheMutex);
                m_cache[norm] = blob;
            }
            *outBlob = blob;
            return SLANG_OK;
        }

        return SLANG_E_NOT_FOUND;
    }

    SLANG_NO_THROW SlangResult SLANG_MCALL getFileUniqueIdentity(const char* path, ISlangBlob** outUniqueIdentity) override
    {
        if (!path || !outUniqueIdentity)
            return SLANG_E_INVALID_ARG;
        *outUniqueIdentity = nullptr;

        if (m_cb.get_unique_identity)
        {
            char buf[2048] = {};
            SlangCResult cres = m_cb.get_unique_identity(path, buf, sizeof(buf), m_cb.user_data);
            if (SLANGC_SUCCEEDED(cres))
            {
                *outUniqueIdentity = slang_createBlob(buf, std::strlen(buf) + 1);
                return *outUniqueIdentity ? SLANG_OK : SLANG_E_OUT_OF_MEMORY;
            }
            return SLANG_E_NOT_FOUND;
        }

        /* Probe existence via loadFile (populates m_cache so the actual load is a cache hit). */
        Slang::ComPtr<ISlangBlob> probe;
        SlangResult loadRes = loadFile(path, probe.writeRef());
        if (SLANG_FAILED(loadRes))
            return SLANG_E_NOT_FOUND;

        std::string norm = simplifyPath(path);
        *outUniqueIdentity = slang_createBlob(norm.c_str(), norm.size() + 1);
        return *outUniqueIdentity ? SLANG_OK : SLANG_E_OUT_OF_MEMORY;
    }

    SLANG_NO_THROW SlangResult SLANG_MCALL calcCombinedPath(
        SlangPathType fromPathType,
        const char* fromPath,
        const char* path,
        ISlangBlob** pathOut) override
    {
        if (!path || !pathOut)
            return SLANG_E_INVALID_ARG;
        *pathOut = nullptr;

        std::filesystem::path p(path);
        std::filesystem::path combined;
        if (p.is_absolute() || !fromPath || fromPath[0] == '\0')
        {
            combined = p;
        }
        else
        {
            std::filesystem::path base(fromPath);
            if (fromPathType == SLANG_PATH_TYPE_FILE)
                base = base.parent_path();
            combined = base / p;
        }

        std::string norm = simplifyPath(combined.generic_string());
        *pathOut = slang_createBlob(norm.c_str(), norm.size() + 1);
        return *pathOut ? SLANG_OK : SLANG_E_OUT_OF_MEMORY;
    }

    SLANG_NO_THROW SlangResult SLANG_MCALL getPathType(const char* path, SlangPathType* pathTypeOut) override
    {
        if (!path || !pathTypeOut)
            return SLANG_E_INVALID_ARG;

        if (m_cb.fallback_to_os_fs)
        {
            std::error_code ec;
            if (std::filesystem::is_directory(path, ec))
            {
                *pathTypeOut = SLANG_PATH_TYPE_DIRECTORY;
                return SLANG_OK;
            }
            if (std::filesystem::is_regular_file(path, ec))
            {
                *pathTypeOut = SLANG_PATH_TYPE_FILE;
                return SLANG_OK;
            }
        }
        *pathTypeOut = SLANG_PATH_TYPE_FILE;
        return SLANG_OK;
    }

    SLANG_NO_THROW SlangResult SLANG_MCALL getPath(PathKind /*kind*/, const char* path, ISlangBlob** outPath) override
    {
        if (!path || !outPath)
            return SLANG_E_INVALID_ARG;
        std::string norm = simplifyPath(path);
        *outPath = slang_createBlob(norm.c_str(), norm.size() + 1);
        return *outPath ? SLANG_OK : SLANG_E_OUT_OF_MEMORY;
    }

    SLANG_NO_THROW void SLANG_MCALL clearCache() override
    {
        std::lock_guard<std::mutex> lock(m_cacheMutex);
        m_cache.clear();
    }

    SLANG_NO_THROW SlangResult SLANG_MCALL enumeratePathContents(
        const char* /*path*/,
        FileSystemContentsCallBack /*callback*/,
        void* /*userData*/) override
    {
        return SLANG_E_NOT_IMPLEMENTED;
    }

    SLANG_NO_THROW OSPathKind SLANG_MCALL getOSPathKind() override
    {
        return m_cb.fallback_to_os_fs ? OSPathKind::OperatingSystem : OSPathKind::None;
    }

private:
    static std::string simplifyPath(const std::string& raw)
    {
        std::filesystem::path p(raw);
        std::string s = p.lexically_normal().generic_string();
        if (s.empty())
            return ".";
        return s;
    }

    std::atomic<uint32_t> m_refCount{1};
    SlangCFileSystemCallbacks m_cb;
    mutable std::mutex m_cacheMutex;
    std::unordered_map<std::string, Slang::ComPtr<ISlangBlob>> m_cache;
};

} // namespace

/* =========================================================================
 * Opaque Handle Wrapper Structs
 * ========================================================================= */
struct SlangCBlob
{
    Slang::ComPtr<ISlangBlob> ptr;
};

struct SlangCGlobalSession
{
    Slang::ComPtr<slang::IGlobalSession> ptr;
};

struct SlangCSession
{
    Slang::ComPtr<slang::ISession> ptr;
    Slang::ComPtr<ISlangFileSystemExt> vfs;
    SlangCDiagnosticCallback diagCb = nullptr;
    void* diagUserData = nullptr;
};

struct SlangCModule
{
    Slang::ComPtr<slang::IModule> ptr;
    SlangCDiagnosticCallback diagCb = nullptr;
    void* diagUserData = nullptr;
};

struct SlangCEntryPoint
{
    Slang::ComPtr<slang::IEntryPoint> ptr;
    SlangCDiagnosticCallback diagCb = nullptr;
    void* diagUserData = nullptr;
};

struct SlangCComponentType
{
    Slang::ComPtr<slang::IComponentType> ptr;
    SlangCDiagnosticCallback diagCb = nullptr;
    void* diagUserData = nullptr;
};

struct SlangCTypeConformance
{
    Slang::ComPtr<slang::ITypeConformance> ptr;
    SlangCDiagnosticCallback diagCb = nullptr;
    void* diagUserData = nullptr;
};

struct SlangCByteCodeRunner
{
    Slang::ComPtr<slang::IByteCodeRunner> ptr;
};

namespace
{

SlangCBlob* wrapBlob(ISlangBlob* raw)
{
    if (!raw)
        return nullptr;
    auto* b = new SlangCBlob();
    b->ptr = raw;
    return b;
}

SlangCBlob* wrapAdoptedBlob(Slang::ComPtr<ISlangBlob>&& ptr)
{
    if (!ptr)
        return nullptr;
    auto* b = new SlangCBlob();
    b->ptr = std::move(ptr);
    return b;
}

void forwardDiagnostics(
    Slang::ComPtr<ISlangBlob>& diag,
    SlangCDiagnosticCallback cb,
    void* userData,
    SlangCBlob** outDiag)
{
    if (diag && diag->getBufferSize() > 0 && cb)
    {
        const char* msg = static_cast<const char*>(diag->getBufferPointer());
        if (msg)
            cb(msg, userData);
    }
    if (outDiag)
        *outDiag = wrapAdoptedBlob(std::move(diag));
}

} // namespace

/* =========================================================================
 * 0. Blob & Global Utilities
 * ========================================================================= */
extern "C" {

SLANGC_API SlangCBlob* slangc_blob_create(const void* data, size_t size)
{
    Slang::ComPtr<ISlangBlob> raw;
    raw.attach(slang_createBlob(data, size));
    return wrapAdoptedBlob(std::move(raw));
}

SLANGC_API const void* slangc_blob_data(const SlangCBlob* blob)
{
    if (!blob || !blob->ptr)
        return nullptr;
    return blob->ptr->getBufferPointer();
}

SLANGC_API size_t slangc_blob_size(const SlangCBlob* blob)
{
    if (!blob || !blob->ptr)
        return 0;
    return blob->ptr->getBufferSize();
}

SLANGC_API const char* slangc_blob_cstr(const SlangCBlob* blob)
{
    if (!blob || !blob->ptr)
        return "";
    const char* p = static_cast<const char*>(blob->ptr->getBufferPointer());
    return p ? p : "";
}

SLANGC_API void slangc_blob_release(SlangCBlob* blob)
{
    delete blob;
}

SLANGC_API void slangc_shutdown(void)
{
    slang_shutdown();
}

SLANGC_API const char* slangc_get_last_internal_error(void)
{
    return slang_getLastInternalErrorMessage();
}

SLANGC_API void slangc_get_api_version(int* major, int* minor, int* patch)
{
    if (major) *major = SLANGC_API_VERSION_MAJOR;
    if (minor) *minor = SLANGC_API_VERSION_MINOR;
    if (patch) *patch = SLANGC_API_VERSION_PATCH;
}

/* =========================================================================
 * 1. Global Session
 * ========================================================================= */
SLANGC_API SlangCResult slangc_global_session_create(
    bool enable_glsl,
    SlangCGlobalSession** out_global)
{
    if (!out_global)
        return SLANGC_E_INVALID_ARG;
    *out_global = nullptr;

    SlangGlobalSessionDesc desc = {};
    desc.structureSize = sizeof(SlangGlobalSessionDesc);
    desc.apiVersion = SLANG_API_VERSION;
    desc.minLanguageVersion = SLANG_LANGUAGE_VERSION_2025;
    desc.enableGLSL = enable_glsl;

    Slang::ComPtr<slang::IGlobalSession> gs;
    SlangResult res = slang_createGlobalSession2(&desc, gs.writeRef());
    if (SLANG_FAILED(res) || !gs)
        return toCResult(res);

    auto* wrapper = new SlangCGlobalSession();
    wrapper->ptr = std::move(gs);
    *out_global = wrapper;
    return SLANGC_OK;
}

SLANGC_API void slangc_global_session_release(SlangCGlobalSession* global)
{
    delete global;
}

SLANGC_API const char* slangc_global_session_get_build_tag(SlangCGlobalSession* global)
{
    if (!global || !global->ptr)
        return "";
    return global->ptr->getBuildTagString();
}

SLANGC_API int32_t slangc_global_session_find_profile(SlangCGlobalSession* global, const char* name)
{
    if (!global || !global->ptr || !name)
        return SLANG_PROFILE_UNKNOWN;
    return static_cast<int32_t>(global->ptr->findProfile(name));
}

SLANGC_API int32_t slangc_global_session_find_capability(SlangCGlobalSession* global, const char* name)
{
    if (!global || !global->ptr || !name)
        return SLANG_CAPABILITY_UNKNOWN;
    return static_cast<int32_t>(global->ptr->findCapability(name));
}

SLANGC_API SlangCResult slangc_global_session_check_target_support(
    SlangCGlobalSession* global,
    SlangCTargetFormat target)
{
    if (!global || !global->ptr)
        return SLANGC_E_INVALID_ARG;
    return toCResult(global->ptr->checkCompileTargetSupport(toSlangTarget(target)));
}

SLANGC_API void slangc_global_session_set_downstream_compiler_path(
    SlangCGlobalSession* global,
    SlangCPassThrough pass_through,
    const char* path)
{
    if (!global || !global->ptr || !path)
        return;
    global->ptr->setDownstreamCompilerPath(toSlangPassThrough(pass_through), path);
}

SLANGC_API void slangc_global_session_set_language_prelude(
    SlangCGlobalSession* global,
    SlangCSourceLanguage language,
    const char* prelude_text)
{
    if (!global || !global->ptr || !prelude_text)
        return;
    global->ptr->setLanguagePrelude(toSlangSourceLanguage(language), prelude_text);
}

SLANGC_API SlangCResult slangc_global_session_get_language_prelude(
    SlangCGlobalSession* global,
    SlangCSourceLanguage language,
    SlangCBlob** out_prelude)
{
    if (!global || !global->ptr || !out_prelude)
        return SLANGC_E_INVALID_ARG;
    *out_prelude = nullptr;
    Slang::ComPtr<ISlangBlob> blob;
    global->ptr->getLanguagePrelude(toSlangSourceLanguage(language), blob.writeRef());
    *out_prelude = wrapAdoptedBlob(std::move(blob));
    return SLANGC_OK;
}

/* =========================================================================
 * 2. Session & Module Loading
 * ========================================================================= */
SLANGC_API SlangCResult slangc_session_create(
    SlangCGlobalSession* global,
    const SlangCSessionDesc* desc,
    SlangCSession** out_session)
{
    if (!global || !global->ptr || !desc || !out_session)
        return SLANGC_E_INVALID_ARG;
    *out_session = nullptr;

    std::vector<slang::TargetDesc> targets;
    std::vector<std::vector<slang::CompilerOptionEntry>> targetOptions;
    targets.reserve(desc->target_count);
    targetOptions.reserve(desc->target_count);

    for (size_t i = 0; i < desc->target_count; ++i)
    {
        const SlangCTargetDesc& ct = desc->targets[i];
        slang::TargetDesc td = {};
        td.structureSize = sizeof(slang::TargetDesc);
        td.format = toSlangTarget(ct.format);
        td.profile = ct.profile ? global->ptr->findProfile(ct.profile) : SLANG_PROFILE_UNKNOWN;
        td.floatingPointMode = toSlangFPMode(ct.fp_mode);
        td.lineDirectiveMode = toSlangLineDirectiveMode(ct.line_directive_mode);
        td.forceGLSLScalarBufferLayout = ct.force_glsl_scalar_layout;

        std::vector<slang::CompilerOptionEntry> opts;
        if (ct.optimization_level != SLANGC_OPT_DEFAULT)
        {
            slang::CompilerOptionEntry opt = {};
            opt.name = slang::CompilerOptionName::Optimization;
            opt.value.kind = slang::CompilerOptionValueKind::Int;
            opt.value.intValue0 = static_cast<int32_t>(ct.optimization_level);
            opts.push_back(opt);
        }
        if (ct.debug_info_level != SLANGC_DEBUG_INFO_NONE)
        {
            slang::CompilerOptionEntry opt = {};
            opt.name = slang::CompilerOptionName::DebugInformation;
            opt.value.kind = slang::CompilerOptionValueKind::Int;
            opt.value.intValue0 = static_cast<int32_t>(ct.debug_info_level);
            opts.push_back(opt);
        }
        if (ct.format == SLANGC_TARGET_SPIRV || ct.format == SLANGC_TARGET_SPIRV_ASM)
        {
            slang::CompilerOptionEntry opt = {};
            opt.name = slang::CompilerOptionName::EmitSpirvDirectly;
            opt.value.kind = slang::CompilerOptionValueKind::Int;
            opt.value.intValue0 = ct.emit_spirv_directly ? 1 : 0;
            opts.push_back(opt);
        }

        targetOptions.push_back(std::move(opts));
        if (!targetOptions.back().empty())
        {
            td.compilerOptionEntries = targetOptions.back().data();
            td.compilerOptionEntryCount = static_cast<uint32_t>(targetOptions.back().size());
        }
        targets.push_back(td);
    }

    std::vector<slang::PreprocessorMacroDesc> macros;
    macros.reserve(desc->macro_count);
    for (size_t i = 0; i < desc->macro_count; ++i)
    {
        slang::PreprocessorMacroDesc md = {};
        md.name = desc->macros[i].name;
        md.value = desc->macros[i].value ? desc->macros[i].value : "";
        macros.push_back(md);
    }

    Slang::ComPtr<ISlangFileSystemExt> vfs;
    if (desc->file_system)
        vfs.attach(new EngineVFSBridge(*desc->file_system));

    slang::SessionDesc sd = {};
    sd.structureSize = sizeof(slang::SessionDesc);
    sd.targets = targets.empty() ? nullptr : targets.data();
    sd.targetCount = static_cast<SlangInt>(targets.size());
    sd.defaultMatrixLayoutMode = toSlangMatrixLayout(desc->default_matrix_layout);
    sd.searchPaths = desc->search_paths;
    sd.searchPathCount = static_cast<SlangInt>(desc->search_path_count);
    sd.preprocessorMacros = macros.empty() ? nullptr : macros.data();
    sd.preprocessorMacroCount = static_cast<SlangInt>(macros.size());
    sd.fileSystem = vfs.get();
    sd.allowGLSLSyntax = desc->allow_glsl_syntax;
    sd.skipSPIRVValidation = desc->skip_spirv_validation;

    Slang::ComPtr<slang::ISession> sess;
    SlangResult res = global->ptr->createSession(sd, sess.writeRef());
    if (SLANG_FAILED(res) || !sess)
        return toCResult(res);

    auto* wrapper = new SlangCSession();
    wrapper->ptr = std::move(sess);
    wrapper->vfs = std::move(vfs);
    wrapper->diagCb = desc->diagnostic_callback;
    wrapper->diagUserData = desc->diagnostic_user_data;
    *out_session = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_session_create_from_cli(
    SlangCGlobalSession* global,
    int argc,
    const char* const* argv,
    const SlangCFileSystemCallbacks* optional_vfs,
    SlangCSession** out_session)
{
    if (!global || !global->ptr || !out_session)
        return SLANGC_E_INVALID_ARG;
    *out_session = nullptr;

    slang::SessionDesc sd = {};
    sd.structureSize = sizeof(slang::SessionDesc);
    Slang::ComPtr<ISlangUnknown> aux;
    SlangResult res = global->ptr->parseCommandLineArguments(argc, argv, &sd, aux.writeRef());
    if (SLANG_FAILED(res))
        return toCResult(res);

    Slang::ComPtr<ISlangFileSystemExt> vfs;
    if (optional_vfs)
    {
        vfs.attach(new EngineVFSBridge(*optional_vfs));
        sd.fileSystem = vfs.get();
    }

    Slang::ComPtr<slang::ISession> sess;
    res = global->ptr->createSession(sd, sess.writeRef());
    if (SLANG_FAILED(res) || !sess)
        return toCResult(res);

    auto* wrapper = new SlangCSession();
    wrapper->ptr = std::move(sess);
    wrapper->vfs = std::move(vfs);
    *out_session = wrapper;
    return SLANGC_OK;
}

SLANGC_API void slangc_session_release(SlangCSession* session)
{
    delete session;
}

SLANGC_API SlangCResult slangc_session_load_module(
    SlangCSession* session,
    const char* module_name,
    SlangCModule** out_module,
    SlangCBlob** out_diagnostics)
{
    if (!session || !session->ptr || !module_name || !out_module)
        return SLANGC_E_INVALID_ARG;
    *out_module = nullptr;

    Slang::ComPtr<ISlangBlob> diag;
    slang::IModule* mod = session->ptr->loadModule(module_name, diag.writeRef());
    forwardDiagnostics(diag, session->diagCb, session->diagUserData, out_diagnostics);
    if (!mod)
        return SLANGC_FAIL;

    auto* wrapper = new SlangCModule();
    wrapper->ptr = mod;
    wrapper->diagCb = session->diagCb;
    wrapper->diagUserData = session->diagUserData;
    *out_module = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_session_load_module_from_source(
    SlangCSession* session,
    const char* module_name,
    const char* path,
    const void* source_data,
    size_t source_size,
    SlangCModule** out_module,
    SlangCBlob** out_diagnostics)
{
    if (!session || !session->ptr || !module_name || !out_module)
        return SLANGC_E_INVALID_ARG;
    *out_module = nullptr;

    Slang::ComPtr<ISlangBlob> srcBlob;
    if (source_data)
        srcBlob.attach(slang_createBlob(source_data, source_size));

    Slang::ComPtr<ISlangBlob> diag;
    slang::IModule* mod = session->ptr->loadModuleFromSource(
        module_name,
        path ? path : module_name,
        srcBlob.get(),
        diag.writeRef());
    forwardDiagnostics(diag, session->diagCb, session->diagUserData, out_diagnostics);
    if (!mod)
        return SLANGC_FAIL;

    auto* wrapper = new SlangCModule();
    wrapper->ptr = mod;
    wrapper->diagCb = session->diagCb;
    wrapper->diagUserData = session->diagUserData;
    *out_module = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_session_load_module_from_source_string(
    SlangCSession* session,
    const char* module_name,
    const char* path,
    const char* source_str,
    SlangCModule** out_module,
    SlangCBlob** out_diagnostics)
{
    if (!session || !session->ptr || !module_name || !source_str || !out_module)
        return SLANGC_E_INVALID_ARG;
    *out_module = nullptr;

    Slang::ComPtr<ISlangBlob> diag;
    slang::IModule* mod = session->ptr->loadModuleFromSourceString(
        module_name,
        path ? path : module_name,
        source_str,
        diag.writeRef());
    forwardDiagnostics(diag, session->diagCb, session->diagUserData, out_diagnostics);
    if (!mod)
        return SLANGC_FAIL;

    auto* wrapper = new SlangCModule();
    wrapper->ptr = mod;
    wrapper->diagCb = session->diagCb;
    wrapper->diagUserData = session->diagUserData;
    *out_module = wrapper;
    return SLANGC_OK;
}

SLANGC_API size_t slangc_session_get_loaded_module_count(SlangCSession* session)
{
    if (!session || !session->ptr)
        return 0;
    return static_cast<size_t>(session->ptr->getLoadedModuleCount());
}

SLANGC_API SlangCModule* slangc_session_get_loaded_module(SlangCSession* session, size_t index)
{
    if (!session || !session->ptr)
        return nullptr;
    slang::IModule* mod = session->ptr->getLoadedModule(static_cast<SlangInt>(index));
    if (!mod)
        return nullptr;
    auto* wrapper = new SlangCModule();
    wrapper->ptr = mod;
    wrapper->diagCb = session->diagCb;
    wrapper->diagUserData = session->diagUserData;
    return wrapper;
}

/* =========================================================================
 * 3. Precompiled IR & Hot-Reload
 * ========================================================================= */
SLANGC_API SlangCResult slangc_module_serialize(
    SlangCModule* module,
    SlangCBlob** out_ir_blob)
{
    if (!module || !module->ptr || !out_ir_blob)
        return SLANGC_E_INVALID_ARG;
    *out_ir_blob = nullptr;

    Slang::ComPtr<ISlangBlob> blob;
    SlangResult res = module->ptr->serialize(blob.writeRef());
    if (SLANG_FAILED(res))
        return toCResult(res);
    *out_ir_blob = wrapAdoptedBlob(std::move(blob));
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_module_write_to_file(
    SlangCModule* module,
    const char* file_path)
{
    if (!module || !module->ptr || !file_path)
        return SLANGC_E_INVALID_ARG;
    return toCResult(module->ptr->writeToFile(file_path));
}

SLANGC_API SlangCResult slangc_session_load_module_from_ir_blob(
    SlangCSession* session,
    const char* module_name,
    const char* path,
    const void* ir_data,
    size_t ir_size,
    SlangCModule** out_module,
    SlangCBlob** out_diagnostics)
{
    if (!session || !session->ptr || !module_name || !ir_data || ir_size == 0 || !out_module)
        return SLANGC_E_INVALID_ARG;
    *out_module = nullptr;

    Slang::ComPtr<ISlangBlob> irBlob;
    irBlob.attach(slang_createBlob(ir_data, ir_size));
    if (!irBlob)
        return SLANGC_E_OUT_OF_MEMORY;

    Slang::ComPtr<ISlangBlob> diag;
    slang::IModule* mod = session->ptr->loadModuleFromIRBlob(
        module_name,
        path ? path : module_name,
        irBlob.get(),
        diag.writeRef());
    forwardDiagnostics(diag, session->diagCb, session->diagUserData, out_diagnostics);
    if (!mod)
        return SLANGC_FAIL;

    auto* wrapper = new SlangCModule();
    wrapper->ptr = mod;
    wrapper->diagCb = session->diagCb;
    wrapper->diagUserData = session->diagUserData;
    *out_module = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_session_load_module_info_from_ir_blob(
    SlangCSession* session,
    const void* ir_data,
    size_t ir_size,
    int64_t* out_module_version,
    const char** out_compiler_version,
    const char** out_module_name)
{
    if (!session || !session->ptr || !ir_data || ir_size == 0)
        return SLANGC_E_INVALID_ARG;

    Slang::ComPtr<ISlangBlob> irBlob;
    irBlob.attach(slang_createBlob(ir_data, ir_size));
    if (!irBlob)
        return SLANGC_E_OUT_OF_MEMORY;

    SlangInt ver = 0;
    const char* compVer = nullptr;
    const char* modName = nullptr;
    SlangResult res = session->ptr->loadModuleInfoFromIRBlob(irBlob.get(), ver, compVer, modName);
    if (SLANG_FAILED(res))
        return toCResult(res);

    if (out_module_version) *out_module_version = static_cast<int64_t>(ver);
    if (out_compiler_version) *out_compiler_version = compVer;
    if (out_module_name) *out_module_name = modName;
    return SLANGC_OK;
}

SLANGC_API bool slangc_session_is_binary_module_up_to_date(
    SlangCSession* session,
    const char* module_path,
    const void* ir_data,
    size_t ir_size)
{
    if (!session || !session->ptr || !module_path || !ir_data || ir_size == 0)
        return false;

    Slang::ComPtr<ISlangBlob> irBlob;
    irBlob.attach(slang_createBlob(ir_data, ir_size));
    if (!irBlob)
        return false;
    return session->ptr->isBinaryModuleUpToDate(module_path, irBlob.get());
}

/* =========================================================================
 * 4. Module Inspection, EntryPoints, Composition, Linking & Specialization
 * ========================================================================= */
SLANGC_API void slangc_module_release(SlangCModule* module)
{
    delete module;
}

SLANGC_API const char* slangc_module_get_name(SlangCModule* module)
{
    if (!module || !module->ptr) return "";
    const char* s = module->ptr->getName();
    return s ? s : "";
}

SLANGC_API const char* slangc_module_get_file_path(SlangCModule* module)
{
    if (!module || !module->ptr) return "";
    const char* s = module->ptr->getFilePath();
    return s ? s : "";
}

SLANGC_API const char* slangc_module_get_unique_identity(SlangCModule* module)
{
    if (!module || !module->ptr) return "";
    const char* s = module->ptr->getUniqueIdentity();
    return s ? s : "";
}

SLANGC_API int32_t slangc_module_get_dependency_file_count(SlangCModule* module)
{
    if (!module || !module->ptr) return 0;
    return module->ptr->getDependencyFileCount();
}

SLANGC_API const char* slangc_module_get_dependency_file_path(SlangCModule* module, int32_t index)
{
    if (!module || !module->ptr) return "";
    const char* s = module->ptr->getDependencyFilePath(index);
    return s ? s : "";
}

SLANGC_API SlangCResult slangc_module_disassemble(SlangCModule* module, SlangCBlob** out_text)
{
    if (!module || !module->ptr || !out_text)
        return SLANGC_E_INVALID_ARG;
    *out_text = nullptr;
    Slang::ComPtr<ISlangBlob> blob;
    SlangResult res = module->ptr->disassemble(blob.writeRef());
    if (SLANG_FAILED(res))
        return toCResult(res);
    *out_text = wrapAdoptedBlob(std::move(blob));
    return SLANGC_OK;
}

SLANGC_API SlangCComponentType* slangc_module_as_component(SlangCModule* module)
{
    if (!module || !module->ptr)
        return nullptr;
    auto* comp = new SlangCComponentType();
    comp->ptr = module->ptr.get();
    comp->diagCb = module->diagCb;
    comp->diagUserData = module->diagUserData;
    return comp;
}

SLANGC_API int32_t slangc_module_get_defined_entry_point_count(SlangCModule* module)
{
    if (!module || !module->ptr) return 0;
    return module->ptr->getDefinedEntryPointCount();
}

SLANGC_API SlangCResult slangc_module_get_defined_entry_point(
    SlangCModule* module,
    int32_t index,
    SlangCEntryPoint** out_entry_point)
{
    if (!module || !module->ptr || !out_entry_point)
        return SLANGC_E_INVALID_ARG;
    *out_entry_point = nullptr;

    Slang::ComPtr<slang::IEntryPoint> ep;
    SlangResult res = module->ptr->getDefinedEntryPoint(index, ep.writeRef());
    if (SLANG_FAILED(res) || !ep)
        return toCResult(res);

    auto* wrapper = new SlangCEntryPoint();
    wrapper->ptr = std::move(ep);
    wrapper->diagCb = module->diagCb;
    wrapper->diagUserData = module->diagUserData;
    *out_entry_point = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_module_find_entry_point_by_name(
    SlangCModule* module,
    const char* name,
    SlangCEntryPoint** out_entry_point)
{
    if (!module || !module->ptr || !name || !out_entry_point)
        return SLANGC_E_INVALID_ARG;
    *out_entry_point = nullptr;

    Slang::ComPtr<slang::IEntryPoint> ep;
    SlangResult res = module->ptr->findEntryPointByName(name, ep.writeRef());
    if (SLANG_FAILED(res) || !ep)
        return toCResult(res);

    auto* wrapper = new SlangCEntryPoint();
    wrapper->ptr = std::move(ep);
    wrapper->diagCb = module->diagCb;
    wrapper->diagUserData = module->diagUserData;
    *out_entry_point = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_module_find_and_check_entry_point(
    SlangCModule* module,
    const char* name,
    SlangCStage stage,
    SlangCEntryPoint** out_entry_point,
    SlangCBlob** out_diagnostics)
{
    if (!module || !module->ptr || !name || !out_entry_point)
        return SLANGC_E_INVALID_ARG;
    *out_entry_point = nullptr;

    Slang::ComPtr<slang::IEntryPoint> ep;
    Slang::ComPtr<ISlangBlob> diag;
    SlangResult res = module->ptr->findAndCheckEntryPoint(
        name,
        toSlangStage(stage),
        ep.writeRef(),
        diag.writeRef());
    forwardDiagnostics(diag, module->diagCb, module->diagUserData, out_diagnostics);
    if (SLANG_FAILED(res) || !ep)
        return toCResult(res);

    auto* wrapper = new SlangCEntryPoint();
    wrapper->ptr = std::move(ep);
    wrapper->diagCb = module->diagCb;
    wrapper->diagUserData = module->diagUserData;
    *out_entry_point = wrapper;
    return SLANGC_OK;
}

SLANGC_API void slangc_entry_point_release(SlangCEntryPoint* entry_point)
{
    delete entry_point;
}

SLANGC_API SlangCComponentType* slangc_entry_point_as_component(SlangCEntryPoint* entry_point)
{
    if (!entry_point || !entry_point->ptr)
        return nullptr;
    auto* comp = new SlangCComponentType();
    comp->ptr = entry_point->ptr.get();
    comp->diagCb = entry_point->diagCb;
    comp->diagUserData = entry_point->diagUserData;
    return comp;
}

SLANGC_API SlangCResult slangc_session_create_composite(
    SlangCSession* session,
    SlangCComponentType* const* components,
    size_t component_count,
    SlangCComponentType** out_composite,
    SlangCBlob** out_diagnostics)
{
    if (!session || !session->ptr || !components || component_count == 0 || !out_composite)
        return SLANGC_E_INVALID_ARG;
    *out_composite = nullptr;

    std::vector<slang::IComponentType*> rawComps;
    rawComps.reserve(component_count);
    for (size_t i = 0; i < component_count; ++i)
    {
        if (!components[i] || !components[i]->ptr)
            return SLANGC_E_INVALID_ARG;
        rawComps.push_back(components[i]->ptr.get());
    }

    Slang::ComPtr<slang::IComponentType> comp;
    Slang::ComPtr<ISlangBlob> diag;
    SlangResult res = session->ptr->createCompositeComponentType(
        rawComps.data(),
        static_cast<SlangInt>(rawComps.size()),
        comp.writeRef(),
        diag.writeRef());
    forwardDiagnostics(diag, session->diagCb, session->diagUserData, out_diagnostics);
    if (SLANG_FAILED(res) || !comp)
        return toCResult(res);

    auto* wrapper = new SlangCComponentType();
    wrapper->ptr = std::move(comp);
    wrapper->diagCb = session->diagCb;
    wrapper->diagUserData = session->diagUserData;
    *out_composite = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_session_create_type_conformance(
    SlangCSession* session,
    SlangCType* type,
    SlangCType* interface_type,
    int64_t conformance_id_override,
    SlangCTypeConformance** out_conformance,
    SlangCBlob** out_diagnostics)
{
    if (!session || !session->ptr || !type || !interface_type || !out_conformance)
        return SLANGC_E_INVALID_ARG;
    *out_conformance = nullptr;

    Slang::ComPtr<slang::ITypeConformance> conf;
    Slang::ComPtr<ISlangBlob> diag;
    SlangResult res = session->ptr->createTypeConformanceComponentType(
        reinterpret_cast<slang::TypeReflection*>(type),
        reinterpret_cast<slang::TypeReflection*>(interface_type),
        conf.writeRef(),
        static_cast<SlangInt>(conformance_id_override),
        diag.writeRef());
    forwardDiagnostics(diag, session->diagCb, session->diagUserData, out_diagnostics);
    if (SLANG_FAILED(res) || !conf)
        return toCResult(res);

    auto* wrapper = new SlangCTypeConformance();
    wrapper->ptr = std::move(conf);
    wrapper->diagCb = session->diagCb;
    wrapper->diagUserData = session->diagUserData;
    *out_conformance = wrapper;
    return SLANGC_OK;
}

SLANGC_API void slangc_type_conformance_release(SlangCTypeConformance* conformance)
{
    delete conformance;
}

SLANGC_API SlangCComponentType* slangc_type_conformance_as_component(SlangCTypeConformance* conformance)
{
    if (!conformance || !conformance->ptr)
        return nullptr;
    auto* comp = new SlangCComponentType();
    comp->ptr = conformance->ptr.get();
    comp->diagCb = conformance->diagCb;
    comp->diagUserData = conformance->diagUserData;
    return comp;
}

SLANGC_API void slangc_component_release(SlangCComponentType* component)
{
    delete component;
}

SLANGC_API int64_t slangc_component_get_specialization_param_count(SlangCComponentType* component)
{
    if (!component || !component->ptr)
        return 0;
    return static_cast<int64_t>(component->ptr->getSpecializationParamCount());
}

SLANGC_API SlangCResult slangc_component_specialize(
    SlangCComponentType* component,
    const SlangCSpecializationArg* args,
    size_t arg_count,
    SlangCComponentType** out_specialized,
    SlangCBlob** out_diagnostics)
{
    if (!component || !component->ptr || !out_specialized)
        return SLANGC_E_INVALID_ARG;
    *out_specialized = nullptr;

    std::vector<slang::SpecializationArg> sargs;
    sargs.reserve(arg_count);
    for (size_t i = 0; i < arg_count; ++i)
    {
        slang::SpecializationArg a = {};
        if (args[i].kind == SLANGC_SPEC_ARG_TYPE)
        {
            a.kind = slang::SpecializationArg::Kind::Type;
            a.type = reinterpret_cast<slang::TypeReflection*>(args[i].type);
        }
        else if (args[i].kind == SLANGC_SPEC_ARG_EXPR)
        {
            a.kind = slang::SpecializationArg::Kind::Expr;
            a.expr = args[i].expr;
        }
        else
        {
            a.kind = slang::SpecializationArg::Kind::Unknown;
        }
        sargs.push_back(a);
    }

    Slang::ComPtr<slang::IComponentType> spec;
    Slang::ComPtr<ISlangBlob> diag;
    SlangResult res = component->ptr->specialize(
        sargs.empty() ? nullptr : sargs.data(),
        static_cast<SlangInt>(sargs.size()),
        spec.writeRef(),
        diag.writeRef());
    forwardDiagnostics(diag, component->diagCb, component->diagUserData, out_diagnostics);
    if (SLANG_FAILED(res) || !spec)
        return toCResult(res);

    auto* wrapper = new SlangCComponentType();
    wrapper->ptr = std::move(spec);
    wrapper->diagCb = component->diagCb;
    wrapper->diagUserData = component->diagUserData;
    *out_specialized = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_component_link(
    SlangCComponentType* component,
    SlangCComponentType** out_linked,
    SlangCBlob** out_diagnostics)
{
    if (!component || !component->ptr || !out_linked)
        return SLANGC_E_INVALID_ARG;
    *out_linked = nullptr;

    Slang::ComPtr<slang::IComponentType> linked;
    Slang::ComPtr<ISlangBlob> diag;
    SlangResult res = component->ptr->link(linked.writeRef(), diag.writeRef());
    forwardDiagnostics(diag, component->diagCb, component->diagUserData, out_diagnostics);
    if (SLANG_FAILED(res) || !linked)
        return toCResult(res);

    auto* wrapper = new SlangCComponentType();
    wrapper->ptr = std::move(linked);
    wrapper->diagCb = component->diagCb;
    wrapper->diagUserData = component->diagUserData;
    *out_linked = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_component_rename_entry_point(
    SlangCComponentType* component,
    const char* new_name,
    SlangCComponentType** out_renamed)
{
    if (!component || !component->ptr || !new_name || !out_renamed)
        return SLANGC_E_INVALID_ARG;
    *out_renamed = nullptr;

    Slang::ComPtr<slang::IComponentType> renamed;
    SlangResult res = component->ptr->renameEntryPoint(new_name, renamed.writeRef());
    if (SLANG_FAILED(res) || !renamed)
        return toCResult(res);

    auto* wrapper = new SlangCComponentType();
    wrapper->ptr = std::move(renamed);
    wrapper->diagCb = component->diagCb;
    wrapper->diagUserData = component->diagUserData;
    *out_renamed = wrapper;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_component_get_entry_point_code(
    SlangCComponentType* component,
    int64_t entry_point_index,
    int64_t target_index,
    SlangCBlob** out_code,
    SlangCBlob** out_diagnostics)
{
    if (!component || !component->ptr || !out_code)
        return SLANGC_E_INVALID_ARG;
    *out_code = nullptr;

    Slang::ComPtr<ISlangBlob> code;
    Slang::ComPtr<ISlangBlob> diag;
    SlangResult res = component->ptr->getEntryPointCode(
        static_cast<SlangInt>(entry_point_index),
        static_cast<SlangInt>(target_index),
        code.writeRef(),
        diag.writeRef());
    forwardDiagnostics(diag, component->diagCb, component->diagUserData, out_diagnostics);
    if (SLANG_FAILED(res) || !code)
        return toCResult(res);

    *out_code = wrapAdoptedBlob(std::move(code));
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_component_get_target_code(
    SlangCComponentType* component,
    int64_t target_index,
    SlangCBlob** out_code,
    SlangCBlob** out_diagnostics)
{
    if (!component || !component->ptr || !out_code)
        return SLANGC_E_INVALID_ARG;
    *out_code = nullptr;

    Slang::ComPtr<ISlangBlob> code;
    Slang::ComPtr<ISlangBlob> diag;
    SlangResult res = component->ptr->getTargetCode(
        static_cast<SlangInt>(target_index),
        code.writeRef(),
        diag.writeRef());
    forwardDiagnostics(diag, component->diagCb, component->diagUserData, out_diagnostics);
    if (SLANG_FAILED(res) || !code)
        return toCResult(res);

    *out_code = wrapAdoptedBlob(std::move(code));
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_component_get_entry_point_hash(
    SlangCComponentType* component,
    int64_t entry_point_index,
    int64_t target_index,
    SlangCBlob** out_hash)
{
    if (!component || !component->ptr || !out_hash)
        return SLANGC_E_INVALID_ARG;
    *out_hash = nullptr;

    Slang::ComPtr<ISlangBlob> hash;
    component->ptr->getEntryPointHash(
        static_cast<SlangInt>(entry_point_index),
        static_cast<SlangInt>(target_index),
        hash.writeRef());
    if (!hash)
        return SLANGC_FAIL;

    *out_hash = wrapAdoptedBlob(std::move(hash));
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_component_is_parameter_location_used(
    SlangCComponentType* component,
    int64_t entry_point_index,
    int64_t target_index,
    SlangCParameterCategory category,
    size_t space_index,
    size_t register_index,
    bool* out_used,
    SlangCBlob** out_diagnostics)
{
    if (!component || !component->ptr || !out_used)
        return SLANGC_E_INVALID_ARG;
    *out_used = false;

    Slang::ComPtr<slang::IMetadata> meta;
    Slang::ComPtr<ISlangBlob> diag;
    SlangResult res = component->ptr->getEntryPointMetadata(
        static_cast<SlangInt>(entry_point_index),
        static_cast<SlangInt>(target_index),
        meta.writeRef(),
        diag.writeRef());
    forwardDiagnostics(diag, component->diagCb, component->diagUserData, out_diagnostics);
    if (SLANG_FAILED(res) || !meta)
        return toCResult(res);

    bool used = false;
    res = meta->isParameterLocationUsed(
        static_cast<SlangParameterCategory>(category),
        static_cast<SlangUInt>(space_index),
        static_cast<SlangUInt>(register_index),
        used);
    if (SLANG_FAILED(res))
        return toCResult(res);
    *out_used = used;
    return SLANGC_OK;
}

/* =========================================================================
 * 5. Full Reflection API
 * ========================================================================= */
SLANGC_API SlangCProgramLayout* slangc_component_get_layout(
    SlangCComponentType* component,
    int64_t target_index,
    SlangCBlob** out_diagnostics)
{
    if (!component || !component->ptr)
        return nullptr;

    Slang::ComPtr<ISlangBlob> diag;
    slang::ProgramLayout* layout = component->ptr->getLayout(
        static_cast<SlangInt>(target_index),
        diag.writeRef());
    forwardDiagnostics(diag, component->diagCb, component->diagUserData, out_diagnostics);
    return reinterpret_cast<SlangCProgramLayout*>(layout);
}

SLANGC_API SlangCResult slangc_layout_to_json(
    SlangCProgramLayout* layout,
    SlangCBlob** out_json)
{
    if (!layout || !out_json)
        return SLANGC_E_INVALID_ARG;
    *out_json = nullptr;
    auto* pl = reinterpret_cast<slang::ProgramLayout*>(layout);
    Slang::ComPtr<ISlangBlob> blob;
    SlangResult res = pl->toJson(blob.writeRef());
    if (SLANG_FAILED(res) || !blob)
        return toCResult(res);
    *out_json = wrapAdoptedBlob(std::move(blob));
    return SLANGC_OK;
}

SLANGC_API uint32_t slangc_layout_get_parameter_count(SlangCProgramLayout* layout)
{
    if (!layout) return 0;
    return reinterpret_cast<slang::ProgramLayout*>(layout)->getParameterCount();
}

SLANGC_API SlangCVarLayout* slangc_layout_get_parameter_by_index(SlangCProgramLayout* layout, uint32_t index)
{
    if (!layout) return nullptr;
    return reinterpret_cast<SlangCVarLayout*>(
        reinterpret_cast<slang::ProgramLayout*>(layout)->getParameterByIndex(index));
}

SLANGC_API uint64_t slangc_layout_get_entry_point_count(SlangCProgramLayout* layout)
{
    if (!layout) return 0;
    return static_cast<uint64_t>(reinterpret_cast<slang::ProgramLayout*>(layout)->getEntryPointCount());
}

SLANGC_API SlangCEntryPointLayout* slangc_layout_get_entry_point_by_index(SlangCProgramLayout* layout, uint64_t index)
{
    if (!layout) return nullptr;
    return reinterpret_cast<SlangCEntryPointLayout*>(
        reinterpret_cast<slang::ProgramLayout*>(layout)->getEntryPointByIndex(static_cast<SlangUInt>(index)));
}

SLANGC_API SlangCEntryPointLayout* slangc_layout_find_entry_point_by_name(SlangCProgramLayout* layout, const char* name)
{
    if (!layout || !name) return nullptr;
    return reinterpret_cast<SlangCEntryPointLayout*>(
        reinterpret_cast<slang::ProgramLayout*>(layout)->findEntryPointByName(name));
}

SLANGC_API SlangCType* slangc_layout_find_type_by_name(SlangCProgramLayout* layout, const char* name)
{
    if (!layout || !name) return nullptr;
    return reinterpret_cast<SlangCType*>(
        reinterpret_cast<slang::ProgramLayout*>(layout)->findTypeByName(name));
}

SLANGC_API SlangCVarLayout* slangc_layout_get_global_params_var_layout(SlangCProgramLayout* layout)
{
    if (!layout) return nullptr;
    return reinterpret_cast<SlangCVarLayout*>(
        reinterpret_cast<slang::ProgramLayout*>(layout)->getGlobalParamsVarLayout());
}

SLANGC_API SlangCTypeLayout* slangc_layout_get_global_params_type_layout(SlangCProgramLayout* layout)
{
    if (!layout) return nullptr;
    return reinterpret_cast<SlangCTypeLayout*>(
        reinterpret_cast<slang::ProgramLayout*>(layout)->getGlobalParamsTypeLayout());
}

SLANGC_API int64_t slangc_layout_get_bindless_space_index(SlangCProgramLayout* layout)
{
    if (!layout) return -1;
    return static_cast<int64_t>(
        reinterpret_cast<slang::ProgramLayout*>(layout)->getBindlessSpaceIndex());
}

/* EntryPointLayout */
SLANGC_API const char* slangc_entry_layout_get_name(SlangCEntryPointLayout* ep)
{
    if (!ep) return "";
    const char* s = reinterpret_cast<slang::EntryPointReflection*>(ep)->getName();
    return s ? s : "";
}

SLANGC_API const char* slangc_entry_layout_get_name_override(SlangCEntryPointLayout* ep)
{
    if (!ep) return "";
    const char* s = reinterpret_cast<slang::EntryPointReflection*>(ep)->getNameOverride();
    return s ? s : "";
}

SLANGC_API SlangCStage slangc_entry_layout_get_stage(SlangCEntryPointLayout* ep)
{
    if (!ep) return SLANGC_STAGE_NONE;
    return fromSlangStage(reinterpret_cast<slang::EntryPointReflection*>(ep)->getStage());
}

SLANGC_API uint32_t slangc_entry_layout_get_parameter_count(SlangCEntryPointLayout* ep)
{
    if (!ep) return 0;
    return reinterpret_cast<slang::EntryPointReflection*>(ep)->getParameterCount();
}

SLANGC_API SlangCVarLayout* slangc_entry_layout_get_parameter_by_index(SlangCEntryPointLayout* ep, uint32_t index)
{
    if (!ep) return nullptr;
    return reinterpret_cast<SlangCVarLayout*>(
        reinterpret_cast<slang::EntryPointReflection*>(ep)->getParameterByIndex(index));
}

SLANGC_API SlangCVarLayout* slangc_entry_layout_get_var_layout(SlangCEntryPointLayout* ep)
{
    if (!ep) return nullptr;
    return reinterpret_cast<SlangCVarLayout*>(
        reinterpret_cast<slang::EntryPointReflection*>(ep)->getVarLayout());
}

SLANGC_API SlangCVarLayout* slangc_entry_layout_get_result_var_layout(SlangCEntryPointLayout* ep)
{
    if (!ep) return nullptr;
    return reinterpret_cast<SlangCVarLayout*>(
        reinterpret_cast<slang::EntryPointReflection*>(ep)->getResultVarLayout());
}

SLANGC_API void slangc_entry_layout_get_compute_thread_group_size(
    SlangCEntryPointLayout* ep,
    uint64_t out_xyz[3])
{
    if (!out_xyz) return;
    out_xyz[0] = out_xyz[1] = out_xyz[2] = 0;
    if (!ep) return;
    SlangUInt dims[3] = {0, 0, 0};
    reinterpret_cast<slang::EntryPointReflection*>(ep)->getComputeThreadGroupSize(3, dims);
    out_xyz[0] = static_cast<uint64_t>(dims[0]);
    out_xyz[1] = static_cast<uint64_t>(dims[1]);
    out_xyz[2] = static_cast<uint64_t>(dims[2]);
}

SLANGC_API bool slangc_entry_layout_has_default_constant_buffer(SlangCEntryPointLayout* ep)
{
    if (!ep) return false;
    return reinterpret_cast<slang::EntryPointReflection*>(ep)->hasDefaultConstantBuffer();
}

/* VarLayout */
SLANGC_API const char* slangc_var_layout_get_name(SlangCVarLayout* var)
{
    if (!var) return "";
    const char* s = reinterpret_cast<slang::VariableLayoutReflection*>(var)->getName();
    return s ? s : "";
}

SLANGC_API SlangCTypeLayout* slangc_var_layout_get_type_layout(SlangCVarLayout* var)
{
    if (!var) return nullptr;
    return reinterpret_cast<SlangCTypeLayout*>(
        reinterpret_cast<slang::VariableLayoutReflection*>(var)->getTypeLayout());
}

SLANGC_API SlangCParameterCategory slangc_var_layout_get_category(SlangCVarLayout* var)
{
    if (!var) return SLANGC_PARAM_NONE;
    return fromSlangCategory(reinterpret_cast<slang::VariableLayoutReflection*>(var)->getCategory());
}

SLANGC_API uint32_t slangc_var_layout_get_category_count(SlangCVarLayout* var)
{
    if (!var) return 0;
    return reinterpret_cast<slang::VariableLayoutReflection*>(var)->getCategoryCount();
}

SLANGC_API SlangCParameterCategory slangc_var_layout_get_category_by_index(SlangCVarLayout* var, uint32_t index)
{
    if (!var) return SLANGC_PARAM_NONE;
    return fromSlangCategory(reinterpret_cast<slang::VariableLayoutReflection*>(var)->getCategoryByIndex(index));
}

SLANGC_API size_t slangc_var_layout_get_offset(SlangCVarLayout* var, SlangCParameterCategory category)
{
    if (!var) return 0;
    return reinterpret_cast<slang::VariableLayoutReflection*>(var)->getOffset(toSlangCategory(category));
}

SLANGC_API uint32_t slangc_var_layout_get_binding_index(SlangCVarLayout* var)
{
    if (!var) return 0;
    return reinterpret_cast<slang::VariableLayoutReflection*>(var)->getBindingIndex();
}

SLANGC_API uint32_t slangc_var_layout_get_binding_space(SlangCVarLayout* var)
{
    if (!var) return 0;
    return reinterpret_cast<slang::VariableLayoutReflection*>(var)->getBindingSpace();
}

SLANGC_API size_t slangc_var_layout_get_binding_space_for_category(SlangCVarLayout* var, SlangCParameterCategory category)
{
    if (!var) return 0;
    return reinterpret_cast<slang::VariableLayoutReflection*>(var)->getBindingSpace(toSlangCategory(category));
}

SLANGC_API const char* slangc_var_layout_get_semantic_name(SlangCVarLayout* var)
{
    if (!var) return "";
    const char* s = reinterpret_cast<slang::VariableLayoutReflection*>(var)->getSemanticName();
    return s ? s : "";
}

SLANGC_API size_t slangc_var_layout_get_semantic_index(SlangCVarLayout* var)
{
    if (!var) return 0;
    return reinterpret_cast<slang::VariableLayoutReflection*>(var)->getSemanticIndex();
}

SLANGC_API SlangCStage slangc_var_layout_get_stage(SlangCVarLayout* var)
{
    if (!var) return SLANGC_STAGE_NONE;
    return fromSlangStage(reinterpret_cast<slang::VariableLayoutReflection*>(var)->getStage());
}

/* TypeLayout */
SLANGC_API const char* slangc_type_layout_get_name(SlangCTypeLayout* type)
{
    if (!type) return "";
    const char* s = reinterpret_cast<slang::TypeLayoutReflection*>(type)->getName();
    return s ? s : "";
}

SLANGC_API SlangCTypeKind slangc_type_layout_get_kind(SlangCTypeLayout* type)
{
    if (!type) return SLANGC_TYPE_KIND_NONE;
    return static_cast<SlangCTypeKind>(reinterpret_cast<slang::TypeLayoutReflection*>(type)->getKind());
}

SLANGC_API SlangCScalarType slangc_type_layout_get_scalar_type(SlangCTypeLayout* type)
{
    if (!type) return SLANGC_SCALAR_NONE;
    return static_cast<SlangCScalarType>(reinterpret_cast<slang::TypeLayoutReflection*>(type)->getScalarType());
}

SLANGC_API uint32_t slangc_type_layout_get_row_count(SlangCTypeLayout* type)
{
    if (!type) return 0;
    return reinterpret_cast<slang::TypeLayoutReflection*>(type)->getRowCount();
}

SLANGC_API uint32_t slangc_type_layout_get_column_count(SlangCTypeLayout* type)
{
    if (!type) return 0;
    return reinterpret_cast<slang::TypeLayoutReflection*>(type)->getColumnCount();
}

SLANGC_API SlangCResourceShape slangc_type_layout_get_resource_shape(SlangCTypeLayout* type)
{
    if (!type) return SLANGC_RESOURCE_NONE;
    return static_cast<SlangCResourceShape>(reinterpret_cast<slang::TypeLayoutReflection*>(type)->getResourceShape());
}

SLANGC_API SlangCResourceAccess slangc_type_layout_get_resource_access(SlangCTypeLayout* type)
{
    if (!type) return SLANGC_RESOURCE_ACCESS_NONE;
    return static_cast<SlangCResourceAccess>(reinterpret_cast<slang::TypeLayoutReflection*>(type)->getResourceAccess());
}

SLANGC_API size_t slangc_type_layout_get_size(SlangCTypeLayout* type, SlangCParameterCategory category)
{
    if (!type) return 0;
    return reinterpret_cast<slang::TypeLayoutReflection*>(type)->getSize(toSlangCategory(category));
}

SLANGC_API size_t slangc_type_layout_get_stride(SlangCTypeLayout* type, SlangCParameterCategory category)
{
    if (!type) return 0;
    return reinterpret_cast<slang::TypeLayoutReflection*>(type)->getStride(toSlangCategory(category));
}

SLANGC_API int32_t slangc_type_layout_get_alignment(SlangCTypeLayout* type, SlangCParameterCategory category)
{
    if (!type) return 0;
    return reinterpret_cast<slang::TypeLayoutReflection*>(type)->getAlignment(toSlangCategory(category));
}

SLANGC_API uint32_t slangc_type_layout_get_field_count(SlangCTypeLayout* type)
{
    if (!type) return 0;
    return reinterpret_cast<slang::TypeLayoutReflection*>(type)->getFieldCount();
}

SLANGC_API SlangCVarLayout* slangc_type_layout_get_field_by_index(SlangCTypeLayout* type, uint32_t index)
{
    if (!type) return nullptr;
    return reinterpret_cast<SlangCVarLayout*>(
        reinterpret_cast<slang::TypeLayoutReflection*>(type)->getFieldByIndex(index));
}

SLANGC_API int64_t slangc_type_layout_find_field_index_by_name(SlangCTypeLayout* type, const char* name)
{
    if (!type || !name) return -1;
    return static_cast<int64_t>(
        reinterpret_cast<slang::TypeLayoutReflection*>(type)->findFieldIndexByName(name));
}

SLANGC_API size_t slangc_type_layout_get_element_count(SlangCTypeLayout* type)
{
    if (!type) return 0;
    return reinterpret_cast<slang::TypeLayoutReflection*>(type)->getElementCount();
}

SLANGC_API size_t slangc_type_layout_get_element_stride(SlangCTypeLayout* type, SlangCParameterCategory category)
{
    if (!type) return 0;
    return reinterpret_cast<slang::TypeLayoutReflection*>(type)->getElementStride(
        static_cast<SlangParameterCategory>(toSlangCategory(category)));
}

SLANGC_API SlangCTypeLayout* slangc_type_layout_get_element_type_layout(SlangCTypeLayout* type)
{
    if (!type) return nullptr;
    return reinterpret_cast<SlangCTypeLayout*>(
        reinterpret_cast<slang::TypeLayoutReflection*>(type)->getElementTypeLayout());
}

SLANGC_API SlangCVarLayout* slangc_type_layout_get_element_var_layout(SlangCTypeLayout* type)
{
    if (!type) return nullptr;
    return reinterpret_cast<SlangCVarLayout*>(
        reinterpret_cast<slang::TypeLayoutReflection*>(type)->getElementVarLayout());
}

SLANGC_API int64_t slangc_type_layout_get_binding_range_count(SlangCTypeLayout* type)
{
    if (!type) return 0;
    return static_cast<int64_t>(reinterpret_cast<slang::TypeLayoutReflection*>(type)->getBindingRangeCount());
}

SLANGC_API SlangCBindingType slangc_type_layout_get_binding_range_type(SlangCTypeLayout* type, int64_t index)
{
    if (!type) return SLANGC_BINDING_UNKNOWN;
    return static_cast<SlangCBindingType>(
        reinterpret_cast<slang::TypeLayoutReflection*>(type)->getBindingRangeType(static_cast<SlangInt>(index)));
}

SLANGC_API int64_t slangc_type_layout_get_binding_range_binding_count(SlangCTypeLayout* type, int64_t index)
{
    if (!type) return 0;
    return static_cast<int64_t>(
        reinterpret_cast<slang::TypeLayoutReflection*>(type)->getBindingRangeBindingCount(static_cast<SlangInt>(index)));
}

SLANGC_API int64_t slangc_type_layout_get_descriptor_set_count(SlangCTypeLayout* type)
{
    if (!type) return 0;
    return static_cast<int64_t>(reinterpret_cast<slang::TypeLayoutReflection*>(type)->getDescriptorSetCount());
}

SLANGC_API SlangCType* slangc_type_layout_get_type(SlangCTypeLayout* type)
{
    if (!type) return nullptr;
    return reinterpret_cast<SlangCType*>(reinterpret_cast<slang::TypeLayoutReflection*>(type)->getType());
}

/* =========================================================================
 * 6. Bytecode Runner / CPU Host VM Execution
 * ========================================================================= */
SLANGC_API SlangCResult slangc_vm_create(SlangCByteCodeRunner** out_vm)
{
    if (!out_vm)
        return SLANGC_E_INVALID_ARG;
    *out_vm = nullptr;

    slang::ByteCodeRunnerDesc desc = {};
    desc.structSize = sizeof(slang::ByteCodeRunnerDesc);

    Slang::ComPtr<slang::IByteCodeRunner> runner;
    SlangResult res = slang_createByteCodeRunner(&desc, runner.writeRef());
    if (SLANG_FAILED(res) || !runner)
        return toCResult(res);

    auto* wrapper = new SlangCByteCodeRunner();
    wrapper->ptr = std::move(runner);
    *out_vm = wrapper;
    return SLANGC_OK;
}

SLANGC_API void slangc_vm_release(SlangCByteCodeRunner* vm)
{
    delete vm;
}

SLANGC_API SlangCResult slangc_vm_load_module(
    SlangCByteCodeRunner* vm,
    const void* bytecode_data,
    size_t bytecode_size)
{
    if (!vm || !vm->ptr || !bytecode_data || bytecode_size == 0)
        return SLANGC_E_INVALID_ARG;

    Slang::ComPtr<ISlangBlob> blob;
    blob.attach(slang_createBlob(bytecode_data, bytecode_size));
    if (!blob)
        return SLANGC_E_OUT_OF_MEMORY;

    return toCResult(vm->ptr->loadModule(blob.get()));
}

SLANGC_API int32_t slangc_vm_find_function_by_name(SlangCByteCodeRunner* vm, const char* name)
{
    if (!vm || !vm->ptr || !name)
        return -1;
    return vm->ptr->findFunctionByName(name);
}

SLANGC_API SlangCResult slangc_vm_select_function_by_index(SlangCByteCodeRunner* vm, uint32_t index)
{
    if (!vm || !vm->ptr)
        return SLANGC_E_INVALID_ARG;
    return toCResult(vm->ptr->selectFunctionByIndex(index));
}

SLANGC_API SlangCResult slangc_vm_get_function_info(
    SlangCByteCodeRunner* vm,
    uint32_t index,
    SlangCVMFuncInfo* out_info)
{
    if (!vm || !vm->ptr || !out_info)
        return SLANGC_E_INVALID_ARG;

    slang::ByteCodeFuncInfo info = {};
    SlangResult res = vm->ptr->getFunctionInfo(index, &info);
    if (SLANG_FAILED(res))
        return toCResult(res);
    out_info->parameter_count = info.parameterCount;
    out_info->return_value_size = info.returnValueSize;
    return SLANGC_OK;
}

SLANGC_API SlangCResult slangc_vm_execute(
    SlangCByteCodeRunner* vm,
    void* arg_data,
    size_t arg_size)
{
    if (!vm || !vm->ptr)
        return SLANGC_E_INVALID_ARG;
    return toCResult(vm->ptr->execute(arg_data, arg_size));
}

SLANGC_API const void* slangc_vm_get_return_value(SlangCByteCodeRunner* vm, size_t* out_size)
{
    if (!vm || !vm->ptr)
    {
        if (out_size) *out_size = 0;
        return nullptr;
    }
    return vm->ptr->getReturnValue(out_size);
}

SLANGC_API void slangc_vm_get_error_string(SlangCByteCodeRunner* vm, SlangCBlob** out_error)
{
    if (!out_error)
        return;
    *out_error = nullptr;
    if (!vm || !vm->ptr)
        return;
    Slang::ComPtr<ISlangBlob> blob;
    vm->ptr->getErrorString(blob.writeRef());
    *out_error = wrapAdoptedBlob(std::move(blob));
}

SLANGC_API SlangCResult slangc_vm_set_print_callback(
    SlangCByteCodeRunner* vm,
    SlangCVMPrintCallback callback,
    void* user_data)
{
    if (!vm || !vm->ptr)
        return SLANGC_E_INVALID_ARG;
    return toCResult(vm->ptr->setPrintCallback(callback, user_data));
}

SLANGC_API SlangCResult slangc_vm_disassemble(
    const void* bytecode_data,
    size_t bytecode_size,
    SlangCBlob** out_disassembly)
{
    if (!bytecode_data || bytecode_size == 0 || !out_disassembly)
        return SLANGC_E_INVALID_ARG;
    *out_disassembly = nullptr;

    Slang::ComPtr<ISlangBlob> inBlob;
    inBlob.attach(slang_createBlob(bytecode_data, bytecode_size));
    if (!inBlob)
        return SLANGC_E_OUT_OF_MEMORY;

    Slang::ComPtr<ISlangBlob> disasm;
    SlangResult res = slang_disassembleByteCode(inBlob.get(), disasm.writeRef());
    if (SLANG_FAILED(res))
        return toCResult(res);
    *out_disassembly = wrapAdoptedBlob(std::move(disasm));
    return SLANGC_OK;
}

/* =========================================================================
 * 7. High-Level One-Shot Convenience Helper
 * ========================================================================= */
SLANGC_API SlangCResult slangc_compile_quick(
    SlangCGlobalSession* global,
    const SlangCQuickCompileDesc* desc,
    SlangCBlob** out_code,
    SlangCBlob** out_reflection_json,
    SlangCBlob** out_diagnostics)
{
    if (!global || !desc || !desc->source_code || !out_code)
        return SLANGC_E_INVALID_ARG;
    *out_code = nullptr;
    if (out_reflection_json) *out_reflection_json = nullptr;
    if (out_diagnostics) *out_diagnostics = nullptr;

    SlangCTargetDesc target = {};
    target.format = desc->target_format;
    target.profile = desc->profile;
    target.optimization_level = desc->optimization_level;
    target.emit_spirv_directly = true;

    SlangCSessionDesc sdesc = {};
    sdesc.targets = &target;
    sdesc.target_count = 1;
    sdesc.search_paths = desc->search_paths;
    sdesc.search_path_count = desc->search_path_count;
    sdesc.macros = desc->macros;
    sdesc.macro_count = desc->macro_count;
    sdesc.default_matrix_layout = desc->matrix_layout;
    sdesc.allow_glsl_syntax = desc->allow_glsl_syntax;
    sdesc.file_system = desc->file_system;

    SlangCSession* session = nullptr;
    SlangCResult res = slangc_session_create(global, &sdesc, &session);
    if (SLANGC_FAILED(res))
        return res;

    const char* vpath = desc->virtual_path ? desc->virtual_path : "quick_shader.slang";
    SlangCModule* mod = nullptr;
    res = slangc_session_load_module_from_source_string(
        session,
        "quick_module",
        vpath,
        desc->source_code,
        &mod,
        out_diagnostics);
    if (SLANGC_FAILED(res))
    {
        slangc_session_release(session);
        return res;
    }

    SlangCEntryPoint* ep = nullptr;
    if (desc->entry_point && desc->entry_point[0] != '\0')
    {
        if (desc->stage != SLANGC_STAGE_NONE)
        {
            res = slangc_module_find_and_check_entry_point(
                mod, desc->entry_point, desc->stage, &ep, out_diagnostics);
        }
        else
        {
            res = slangc_module_find_entry_point_by_name(mod, desc->entry_point, &ep);
        }
        if (SLANGC_FAILED(res))
        {
            slangc_module_release(mod);
            slangc_session_release(session);
            return res;
        }
    }

    SlangCComponentType* modComp = slangc_module_as_component(mod);
    SlangCComponentType* epComp = ep ? slangc_entry_point_as_component(ep) : nullptr;
    SlangCComponentType* composite = nullptr;

    if (epComp)
    {
        SlangCComponentType* parts[2] = { modComp, epComp };
        res = slangc_session_create_composite(session, parts, 2, &composite, out_diagnostics);
    }
    else
    {
        SlangCComponentType* parts[1] = { modComp };
        res = slangc_session_create_composite(session, parts, 1, &composite, out_diagnostics);
    }

    slangc_component_release(epComp);
    slangc_component_release(modComp);
    slangc_entry_point_release(ep);
    slangc_module_release(mod);

    if (SLANGC_FAILED(res))
    {
        slangc_session_release(session);
        return res;
    }

    SlangCComponentType* linked = nullptr;
    res = slangc_component_link(composite, &linked, out_diagnostics);
    slangc_component_release(composite);
    if (SLANGC_FAILED(res))
    {
        slangc_session_release(session);
        return res;
    }

    if (out_reflection_json)
    {
        SlangCProgramLayout* layout = slangc_component_get_layout(linked, 0, nullptr);
        if (layout)
            slangc_layout_to_json(layout, out_reflection_json);
    }

    if (desc->entry_point && desc->entry_point[0] != '\0')
        res = slangc_component_get_entry_point_code(linked, 0, 0, out_code, out_diagnostics);
    else
        res = slangc_component_get_target_code(linked, 0, out_code, out_diagnostics);

    slangc_component_release(linked);
    slangc_session_release(session);
    return res;
}

} // extern "C"
