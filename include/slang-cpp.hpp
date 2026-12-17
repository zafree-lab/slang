/**
 * @file slang-cpp.hpp
 * @brief Header-only C++17 RAII wrapper over the Slang Full C-ABI (slang-c.h).
 *
 * Safe across DLL/SO boundaries (calls pure C-ABI functions internally) while
 * providing ergonomic move-only RAII handles, std::string / std::vector helpers,
 * and lambda-based Engine VFS / Diagnostic hooks.
 */

#ifndef SLANG_CPP_WRAPPER_HPP
#define SLANG_CPP_WRAPPER_HPP

#include "slang-c.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace slangc
{

/* =========================================================================
 * Generic Move-Only Handle Helper
 * ========================================================================= */
template <typename T, void (*ReleaseFn)(T*)>
class UniqueHandle
{
public:
    UniqueHandle() = default;
    explicit UniqueHandle(T* ptr) noexcept : m_ptr(ptr) {}
    ~UniqueHandle() { reset(); }

    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;

    UniqueHandle(UniqueHandle&& other) noexcept : m_ptr(other.m_ptr) { other.m_ptr = nullptr; }
    UniqueHandle& operator=(UniqueHandle&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            m_ptr = other.m_ptr;
            other.m_ptr = nullptr;
        }
        return *this;
    }

    void reset(T* ptr = nullptr) noexcept
    {
        if (m_ptr)
            ReleaseFn(m_ptr);
        m_ptr = ptr;
    }

    T* release() noexcept
    {
        T* p = m_ptr;
        m_ptr = nullptr;
        return p;
    }

    T* get() const noexcept { return m_ptr; }
    T** writeRef() noexcept
    {
        reset();
        return &m_ptr;
    }

    explicit operator bool() const noexcept { return m_ptr != nullptr; }

protected:
    T* m_ptr = nullptr;
};

/* =========================================================================
 * Blob
 * ========================================================================= */
class Blob : public UniqueHandle<SlangCBlob, slangc_blob_release>
{
public:
    using UniqueHandle::UniqueHandle;

    static Blob create(const void* data, size_t size)
    {
        return Blob(slangc_blob_create(data, size));
    }

    const void* data() const noexcept { return slangc_blob_data(m_ptr); }
    size_t size() const noexcept { return slangc_blob_size(m_ptr); }
    const char* c_str() const noexcept { return slangc_blob_cstr(m_ptr); }

    std::string toString() const
    {
        if (!m_ptr) return {};
        const char* p = static_cast<const char*>(data());
        size_t n = size();
        if (!p || n == 0) return {};
        if (p[n - 1] == '\0') --n;
        return std::string(p, n);
    }

    std::vector<uint8_t> toBytes() const
    {
        if (!m_ptr || size() == 0) return {};
        const auto* p = static_cast<const uint8_t*>(data());
        return std::vector<uint8_t>(p, p + size());
    }
};

/* =========================================================================
 * Reflection Views (Non-owning, valid for parent Session/Component lifetime)
 * ========================================================================= */
class TypeLayout;

class VarLayout
{
public:
    explicit VarLayout(SlangCVarLayout* p = nullptr) noexcept : m_ptr(p) {}
    explicit operator bool() const noexcept { return m_ptr != nullptr; }
    SlangCVarLayout* get() const noexcept { return m_ptr; }

    const char* name() const noexcept { return slangc_var_layout_get_name(m_ptr); }
    TypeLayout typeLayout() const noexcept;
    SlangCParameterCategory category() const noexcept { return slangc_var_layout_get_category(m_ptr); }
    uint32_t categoryCount() const noexcept { return slangc_var_layout_get_category_count(m_ptr); }
    SlangCParameterCategory categoryAt(uint32_t i) const noexcept { return slangc_var_layout_get_category_by_index(m_ptr, i); }
    size_t offset(SlangCParameterCategory cat = SLANGC_PARAM_UNIFORM) const noexcept { return slangc_var_layout_get_offset(m_ptr, cat); }
    uint32_t bindingIndex() const noexcept { return slangc_var_layout_get_binding_index(m_ptr); }
    uint32_t bindingSpace() const noexcept { return slangc_var_layout_get_binding_space(m_ptr); }
    const char* semanticName() const noexcept { return slangc_var_layout_get_semantic_name(m_ptr); }
    size_t semanticIndex() const noexcept { return slangc_var_layout_get_semantic_index(m_ptr); }
    SlangCStage stage() const noexcept { return slangc_var_layout_get_stage(m_ptr); }

private:
    SlangCVarLayout* m_ptr = nullptr;
};

class TypeLayout
{
public:
    explicit TypeLayout(SlangCTypeLayout* p = nullptr) noexcept : m_ptr(p) {}
    explicit operator bool() const noexcept { return m_ptr != nullptr; }
    SlangCTypeLayout* get() const noexcept { return m_ptr; }

    const char* name() const noexcept { return slangc_type_layout_get_name(m_ptr); }
    SlangCTypeKind kind() const noexcept { return slangc_type_layout_get_kind(m_ptr); }
    SlangCScalarType scalarType() const noexcept { return slangc_type_layout_get_scalar_type(m_ptr); }
    uint32_t rowCount() const noexcept { return slangc_type_layout_get_row_count(m_ptr); }
    uint32_t columnCount() const noexcept { return slangc_type_layout_get_column_count(m_ptr); }
    SlangCResourceShape resourceShape() const noexcept { return slangc_type_layout_get_resource_shape(m_ptr); }
    SlangCResourceAccess resourceAccess() const noexcept { return slangc_type_layout_get_resource_access(m_ptr); }
    size_t size(SlangCParameterCategory cat = SLANGC_PARAM_UNIFORM) const noexcept { return slangc_type_layout_get_size(m_ptr, cat); }
    size_t stride(SlangCParameterCategory cat = SLANGC_PARAM_UNIFORM) const noexcept { return slangc_type_layout_get_stride(m_ptr, cat); }
    int32_t alignment(SlangCParameterCategory cat = SLANGC_PARAM_UNIFORM) const noexcept { return slangc_type_layout_get_alignment(m_ptr, cat); }
    uint32_t fieldCount() const noexcept { return slangc_type_layout_get_field_count(m_ptr); }
    VarLayout fieldAt(uint32_t i) const noexcept { return VarLayout(slangc_type_layout_get_field_by_index(m_ptr, i)); }
    int64_t findFieldIndex(const char* n) const noexcept { return slangc_type_layout_find_field_index_by_name(m_ptr, n); }
    size_t elementCount() const noexcept { return slangc_type_layout_get_element_count(m_ptr); }
    size_t elementStride(SlangCParameterCategory cat = SLANGC_PARAM_UNIFORM) const noexcept { return slangc_type_layout_get_element_stride(m_ptr, cat); }
    TypeLayout elementTypeLayout() const noexcept { return TypeLayout(slangc_type_layout_get_element_type_layout(m_ptr)); }
    VarLayout elementVarLayout() const noexcept { return VarLayout(slangc_type_layout_get_element_var_layout(m_ptr)); }
    int64_t bindingRangeCount() const noexcept { return slangc_type_layout_get_binding_range_count(m_ptr); }
    SlangCBindingType bindingRangeType(int64_t i) const noexcept { return slangc_type_layout_get_binding_range_type(m_ptr, i); }
    int64_t bindingRangeBindingCount(int64_t i) const noexcept { return slangc_type_layout_get_binding_range_binding_count(m_ptr, i); }
    int64_t descriptorSetCount() const noexcept { return slangc_type_layout_get_descriptor_set_count(m_ptr); }
    SlangCType* type() const noexcept { return slangc_type_layout_get_type(m_ptr); }

private:
    SlangCTypeLayout* m_ptr = nullptr;
};

inline TypeLayout VarLayout::typeLayout() const noexcept
{
    return TypeLayout(slangc_var_layout_get_type_layout(m_ptr));
}

class EntryPointLayout
{
public:
    explicit EntryPointLayout(SlangCEntryPointLayout* p = nullptr) noexcept : m_ptr(p) {}
    explicit operator bool() const noexcept { return m_ptr != nullptr; }
    SlangCEntryPointLayout* get() const noexcept { return m_ptr; }

    const char* name() const noexcept { return slangc_entry_layout_get_name(m_ptr); }
    const char* nameOverride() const noexcept { return slangc_entry_layout_get_name_override(m_ptr); }
    SlangCStage stage() const noexcept { return slangc_entry_layout_get_stage(m_ptr); }
    uint32_t parameterCount() const noexcept { return slangc_entry_layout_get_parameter_count(m_ptr); }
    VarLayout parameterAt(uint32_t i) const noexcept { return VarLayout(slangc_entry_layout_get_parameter_by_index(m_ptr, i)); }
    VarLayout varLayout() const noexcept { return VarLayout(slangc_entry_layout_get_var_layout(m_ptr)); }
    VarLayout resultVarLayout() const noexcept { return VarLayout(slangc_entry_layout_get_result_var_layout(m_ptr)); }
    void computeThreadGroupSize(uint64_t out_xyz[3]) const noexcept { slangc_entry_layout_get_compute_thread_group_size(m_ptr, out_xyz); }
    bool hasDefaultConstantBuffer() const noexcept { return slangc_entry_layout_has_default_constant_buffer(m_ptr); }

private:
    SlangCEntryPointLayout* m_ptr = nullptr;
};

class ProgramLayout
{
public:
    explicit ProgramLayout(SlangCProgramLayout* p = nullptr) noexcept : m_ptr(p) {}
    explicit operator bool() const noexcept { return m_ptr != nullptr; }
    SlangCProgramLayout* get() const noexcept { return m_ptr; }

    Blob toJson(SlangCResult* outRes = nullptr) const
    {
        Blob b;
        SlangCResult r = slangc_layout_to_json(m_ptr, b.writeRef());
        if (outRes) *outRes = r;
        return b;
    }

    uint32_t parameterCount() const noexcept { return slangc_layout_get_parameter_count(m_ptr); }
    VarLayout parameterAt(uint32_t i) const noexcept { return VarLayout(slangc_layout_get_parameter_by_index(m_ptr, i)); }
    uint64_t entryPointCount() const noexcept { return slangc_layout_get_entry_point_count(m_ptr); }
    EntryPointLayout entryPointAt(uint64_t i) const noexcept { return EntryPointLayout(slangc_layout_get_entry_point_by_index(m_ptr, i)); }
    EntryPointLayout findEntryPoint(const char* name) const noexcept { return EntryPointLayout(slangc_layout_find_entry_point_by_name(m_ptr, name)); }
    SlangCType* findType(const char* name) const noexcept { return slangc_layout_find_type_by_name(m_ptr, name); }
    VarLayout globalParamsVarLayout() const noexcept { return VarLayout(slangc_layout_get_global_params_var_layout(m_ptr)); }
    TypeLayout globalParamsTypeLayout() const noexcept { return TypeLayout(slangc_layout_get_global_params_type_layout(m_ptr)); }
    int64_t bindlessSpaceIndex() const noexcept { return slangc_layout_get_bindless_space_index(m_ptr); }

private:
    SlangCProgramLayout* m_ptr = nullptr;
};

/* =========================================================================
 * ComponentType, EntryPoint, Module
 * ========================================================================= */
class ComponentType : public UniqueHandle<SlangCComponentType, slangc_component_release>
{
public:
    using UniqueHandle::UniqueHandle;

    int64_t specializationParamCount() const noexcept { return slangc_component_get_specialization_param_count(m_ptr); }

    ComponentType specialize(const std::vector<SlangCSpecializationArg>& args, Blob* outDiag = nullptr, SlangCResult* outRes = nullptr) const
    {
        ComponentType out;
        SlangCResult r = slangc_component_specialize(
            m_ptr, args.data(), args.size(), out.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return out;
    }

    ComponentType link(Blob* outDiag = nullptr, SlangCResult* outRes = nullptr) const
    {
        ComponentType out;
        SlangCResult r = slangc_component_link(m_ptr, out.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return out;
    }

    ComponentType renameEntryPoint(const char* newName, SlangCResult* outRes = nullptr) const
    {
        ComponentType out;
        SlangCResult r = slangc_component_rename_entry_point(m_ptr, newName, out.writeRef());
        if (outRes) *outRes = r;
        return out;
    }

    ProgramLayout layout(int64_t targetIndex = 0, Blob* outDiag = nullptr) const
    {
        return ProgramLayout(slangc_component_get_layout(
            m_ptr, targetIndex, outDiag ? outDiag->writeRef() : nullptr));
    }

    Blob entryPointCode(int64_t entryIndex = 0, int64_t targetIndex = 0, Blob* outDiag = nullptr, SlangCResult* outRes = nullptr) const
    {
        Blob code;
        SlangCResult r = slangc_component_get_entry_point_code(
            m_ptr, entryIndex, targetIndex, code.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return code;
    }

    Blob targetCode(int64_t targetIndex = 0, Blob* outDiag = nullptr, SlangCResult* outRes = nullptr) const
    {
        Blob code;
        SlangCResult r = slangc_component_get_target_code(
            m_ptr, targetIndex, code.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return code;
    }

    Blob entryPointHash(int64_t entryIndex = 0, int64_t targetIndex = 0) const
    {
        Blob hash;
        slangc_component_get_entry_point_hash(m_ptr, entryIndex, targetIndex, hash.writeRef());
        return hash;
    }
};

class EntryPoint : public UniqueHandle<SlangCEntryPoint, slangc_entry_point_release>
{
public:
    using UniqueHandle::UniqueHandle;

    ComponentType asComponent() const { return ComponentType(slangc_entry_point_as_component(m_ptr)); }
};

class Module : public UniqueHandle<SlangCModule, slangc_module_release>
{
public:
    using UniqueHandle::UniqueHandle;

    const char* name() const noexcept { return slangc_module_get_name(m_ptr); }
    const char* filePath() const noexcept { return slangc_module_get_file_path(m_ptr); }
    const char* uniqueIdentity() const noexcept { return slangc_module_get_unique_identity(m_ptr); }
    int32_t dependencyFileCount() const noexcept { return slangc_module_get_dependency_file_count(m_ptr); }
    const char* dependencyFilePath(int32_t i) const noexcept { return slangc_module_get_dependency_file_path(m_ptr, i); }

    ComponentType asComponent() const { return ComponentType(slangc_module_as_component(m_ptr)); }

    int32_t definedEntryPointCount() const noexcept { return slangc_module_get_defined_entry_point_count(m_ptr); }

    EntryPoint definedEntryPoint(int32_t index) const
    {
        EntryPoint ep;
        slangc_module_get_defined_entry_point(m_ptr, index, ep.writeRef());
        return ep;
    }

    EntryPoint findEntryPoint(const char* name) const
    {
        EntryPoint ep;
        slangc_module_find_entry_point_by_name(m_ptr, name, ep.writeRef());
        return ep;
    }

    EntryPoint findAndCheckEntryPoint(const char* name, SlangCStage stage, Blob* outDiag = nullptr, SlangCResult* outRes = nullptr) const
    {
        EntryPoint ep;
        SlangCResult r = slangc_module_find_and_check_entry_point(
            m_ptr, name, stage, ep.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return ep;
    }

    Blob serialize(SlangCResult* outRes = nullptr) const
    {
        Blob ir;
        SlangCResult r = slangc_module_serialize(m_ptr, ir.writeRef());
        if (outRes) *outRes = r;
        return ir;
    }

    SlangCResult writeToFile(const char* path) const { return slangc_module_write_to_file(m_ptr, path); }

    Blob disassemble(SlangCResult* outRes = nullptr) const
    {
        Blob text;
        SlangCResult r = slangc_module_disassemble(m_ptr, text.writeRef());
        if (outRes) *outRes = r;
        return text;
    }
};

/* =========================================================================
 * Lambda-based VFS Adapter for C++ Engines
 * ========================================================================= */
class VfsAdapter
{
public:
    using LoadFn = std::function<bool(std::string_view path, std::vector<uint8_t>& outBytes)>;

    explicit VfsAdapter(LoadFn fn, bool fallbackToOsFs = false)
        : m_loadFn(std::move(fn))
    {
        m_cb.load_file = &VfsAdapter::trampolineLoad;
        m_cb.free_buffer = &VfsAdapter::trampolineFree;
        m_cb.get_unique_identity = nullptr;
        m_cb.fallback_to_os_fs = fallbackToOsFs;
        m_cb.user_data = this;
    }

    const SlangCFileSystemCallbacks* callbacks() const noexcept { return &m_cb; }

private:
    static SlangCResult trampolineLoad(const char* path, void** outData, size_t* outSize, void* ud)
    {
        auto* self = static_cast<VfsAdapter*>(ud);
        if (!self || !self->m_loadFn || !path)
            return SLANGC_E_NOT_FOUND;
        std::vector<uint8_t> bytes;
        if (!self->m_loadFn(path, bytes))
            return SLANGC_E_NOT_FOUND;
        void* buf = bytes.empty() ? nullptr : std::malloc(bytes.size());
        if (!bytes.empty() && !buf)
            return SLANGC_E_OUT_OF_MEMORY;
        if (buf)
            std::memcpy(buf, bytes.data(), bytes.size());
        *outData = buf;
        *outSize = bytes.size();
        return SLANGC_OK;
    }

    static void trampolineFree(void* data, void* /*ud*/)
    {
        std::free(data);
    }

    LoadFn m_loadFn;
    SlangCFileSystemCallbacks m_cb{};
};

/* =========================================================================
 * Session & GlobalSession
 * ========================================================================= */
class Session : public UniqueHandle<SlangCSession, slangc_session_release>
{
public:
    using UniqueHandle::UniqueHandle;

    Module loadModule(const char* name, Blob* outDiag = nullptr, SlangCResult* outRes = nullptr) const
    {
        Module mod;
        SlangCResult r = slangc_session_load_module(m_ptr, name, mod.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return mod;
    }

    Module loadModuleFromSourceString(
        const char* moduleName,
        const char* path,
        const char* sourceStr,
        Blob* outDiag = nullptr,
        SlangCResult* outRes = nullptr) const
    {
        Module mod;
        SlangCResult r = slangc_session_load_module_from_source_string(
            m_ptr, moduleName, path, sourceStr, mod.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return mod;
    }

    Module loadModuleFromIR(
        const char* moduleName,
        const char* path,
        const void* irData,
        size_t irSize,
        Blob* outDiag = nullptr,
        SlangCResult* outRes = nullptr) const
    {
        Module mod;
        SlangCResult r = slangc_session_load_module_from_ir_blob(
            m_ptr, moduleName, path, irData, irSize, mod.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return mod;
    }

    bool isBinaryModuleUpToDate(const char* modulePath, const Blob& irBlob) const
    {
        return slangc_session_is_binary_module_up_to_date(m_ptr, modulePath, irBlob.data(), irBlob.size());
    }

    ComponentType createComposite(
        const std::vector<SlangCComponentType*>& parts,
        Blob* outDiag = nullptr,
        SlangCResult* outRes = nullptr) const
    {
        ComponentType comp;
        SlangCResult r = slangc_session_create_composite(
            m_ptr, parts.data(), parts.size(), comp.writeRef(), outDiag ? outDiag->writeRef() : nullptr);
        if (outRes) *outRes = r;
        return comp;
    }
};

class GlobalSession : public UniqueHandle<SlangCGlobalSession, slangc_global_session_release>
{
public:
    using UniqueHandle::UniqueHandle;

    static GlobalSession create(bool enableGlsl = true, SlangCResult* outRes = nullptr)
    {
        GlobalSession gs;
        SlangCResult r = slangc_global_session_create(enableGlsl, gs.writeRef());
        if (outRes) *outRes = r;
        return gs;
    }

    const char* buildTag() const noexcept { return slangc_global_session_get_build_tag(m_ptr); }
    int32_t findProfile(const char* name) const noexcept { return slangc_global_session_find_profile(m_ptr, name); }
    int32_t findCapability(const char* name) const noexcept { return slangc_global_session_find_capability(m_ptr, name); }
    bool isTargetSupported(SlangCTargetFormat target) const noexcept
    {
        return SLANGC_SUCCEEDED(slangc_global_session_check_target_support(m_ptr, target));
    }

    Session createSession(const SlangCSessionDesc& desc, SlangCResult* outRes = nullptr) const
    {
        Session sess;
        SlangCResult r = slangc_session_create(m_ptr, &desc, sess.writeRef());
        if (outRes) *outRes = r;
        return sess;
    }

    Session createSessionFromCli(
        const std::vector<const char*>& args,
        const SlangCFileSystemCallbacks* optionalVfs = nullptr,
        SlangCResult* outRes = nullptr) const
    {
        Session sess;
        SlangCResult r = slangc_session_create_from_cli(
            m_ptr, static_cast<int>(args.size()), args.data(), optionalVfs, sess.writeRef());
        if (outRes) *outRes = r;
        return sess;
    }
};

/* =========================================================================
 * ByteCodeRunner (Slang Host VM)
 * ========================================================================= */
class ByteCodeRunner : public UniqueHandle<SlangCByteCodeRunner, slangc_vm_release>
{
public:
    using UniqueHandle::UniqueHandle;

    static ByteCodeRunner create(SlangCResult* outRes = nullptr)
    {
        ByteCodeRunner vm;
        SlangCResult r = slangc_vm_create(vm.writeRef());
        if (outRes) *outRes = r;
        return vm;
    }

    SlangCResult loadModule(const Blob& bytecode) const
    {
        return slangc_vm_load_module(m_ptr, bytecode.data(), bytecode.size());
    }

    int32_t findFunction(const char* name) const noexcept { return slangc_vm_find_function_by_name(m_ptr, name); }
    SlangCResult selectFunction(uint32_t index) const noexcept { return slangc_vm_select_function_by_index(m_ptr, index); }
    SlangCResult execute(void* argData = nullptr, size_t argSize = 0) const noexcept { return slangc_vm_execute(m_ptr, argData, argSize); }
    const void* returnValue(size_t* outSize = nullptr) const noexcept { return slangc_vm_get_return_value(m_ptr, outSize); }

    Blob errorString() const
    {
        Blob b;
        slangc_vm_get_error_string(m_ptr, b.writeRef());
        return b;
    }

    static Blob disassemble(const Blob& bytecode, SlangCResult* outRes = nullptr)
    {
        Blob b;
        SlangCResult r = slangc_vm_disassemble(bytecode.data(), bytecode.size(), b.writeRef());
        if (outRes) *outRes = r;
        return b;
    }
};

} // namespace slangc

#endif /* SLANG_CPP_WRAPPER_HPP */
