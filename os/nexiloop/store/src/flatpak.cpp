#include "flatpak.h"

#include <dlfcn.h>

#include <cstdio>
#include <cstring>
#include <mutex>

namespace store::flatpak {

namespace {

using gboolean = int;
using gulong = unsigned long;
struct GError
{
    uint32_t domain;
    int code;
    char* message;
};
struct GPtrArray
{
    void** pdata;
    unsigned len;
};
struct GList
{
    void* data;
    GList* next;
    GList* prev;
};
using GCallback = void (*)();

struct Api
{
    void* handle = nullptr;
    // GLib / GObject / GIO (reached through libflatpak's own dependencies)
    void (*g_object_unref)(void*);
    void (*g_error_free)(GError*);
    void (*g_free)(void*);
    void (*g_ptr_array_unref)(GPtrArray*);
    void (*g_list_free_full)(GList*, void (*)(void*));
    gulong (*g_signal_connect_data)(void*, const char*, GCallback, void*, void*, int);
    void* (*g_cancellable_new)();
    void (*g_cancellable_cancel)(void*);
    void* (*g_main_context_new)();
    void (*g_main_context_push_thread_default)(void*);
    void (*g_main_context_pop_thread_default)(void*);
    void (*g_main_context_unref)(void*);
    void* (*g_bytes_new)(const void*, size_t);
    void (*g_bytes_unref)(void*);
    // libflatpak
    void* (*installation_new_user)(void*, GError**);
    void* (*installation_new_system)(void*, GError**);
    GPtrArray* (*list_installed_refs_by_kind)(void*, int, void*, GError**);
    GPtrArray* (*list_installed_refs_for_update)(void*, void*, GError**);
    gboolean (*update_appstream_full_sync)(void*, const char*, const char*, void*, void*, gboolean*, void*, GError**);
    void* (*get_remote_by_name)(void*, const char*, void*, GError**);
    void* (*remote_new_from_file)(const char*, void*, GError**);
    gboolean (*add_remote)(void*, void*, gboolean, void*, GError**);
    const char* (*ref_get_name)(void*);
    char* (*ref_format_ref)(void*);
    const char* (*installed_ref_get_appdata_name)(void*);
    const char* (*installed_ref_get_appdata_version)(void*);
    const char* (*installed_ref_get_origin)(void*);
    uint64_t (*installed_ref_get_installed_size)(void*);
    void* (*transaction_new_for_installation)(void*, void*, GError**);
    gboolean (*transaction_add_install)(void*, const char*, const char*, const char**, GError**);
    gboolean (*transaction_add_uninstall)(void*, const char*, GError**);
    gboolean (*transaction_add_update)(void*, const char*, const char**, const char*, GError**);
    void (*transaction_add_default_dependency_sources)(void*);
    gboolean (*transaction_run)(void*, void*, GError**);
    GList* (*transaction_get_operations)(void*);
    int (*progress_get_progress)(void*);
    char* (*progress_get_status)(void*);
    void (*progress_set_update_frequency)(void*, unsigned);
    const char* (*operation_get_ref)(void*);
    int (*operation_get_operation_type)(void*);
};

Api* api()
{
    static Api a;
    static std::once_flag once;
    std::call_once(once, [] {
        void* h = dlopen("libflatpak.so.0", RTLD_NOW | RTLD_GLOBAL);
        if (!h) {
            std::fprintf(stderr, "nexiloop-store: Flatpak is not available (%s)\n", dlerror());
            return;
        }
        bool ok = true;
        auto sym = [&](auto& fn, const char* name) {
            void* p = dlsym(h, name);
            if (!p) {
                std::fprintf(stderr, "nexiloop-store: libflatpak lacks %s\n", name);
                ok = false;
            }
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(p);
        };
        sym(a.g_object_unref, "g_object_unref");
        sym(a.g_error_free, "g_error_free");
        sym(a.g_free, "g_free");
        sym(a.g_ptr_array_unref, "g_ptr_array_unref");
        sym(a.g_list_free_full, "g_list_free_full");
        sym(a.g_signal_connect_data, "g_signal_connect_data");
        sym(a.g_cancellable_new, "g_cancellable_new");
        sym(a.g_cancellable_cancel, "g_cancellable_cancel");
        sym(a.g_main_context_new, "g_main_context_new");
        sym(a.g_main_context_push_thread_default, "g_main_context_push_thread_default");
        sym(a.g_main_context_pop_thread_default, "g_main_context_pop_thread_default");
        sym(a.g_main_context_unref, "g_main_context_unref");
        sym(a.g_bytes_new, "g_bytes_new");
        sym(a.g_bytes_unref, "g_bytes_unref");
        sym(a.installation_new_user, "flatpak_installation_new_user");
        sym(a.installation_new_system, "flatpak_installation_new_system");
        sym(a.list_installed_refs_by_kind, "flatpak_installation_list_installed_refs_by_kind");
        sym(a.list_installed_refs_for_update, "flatpak_installation_list_installed_refs_for_update");
        sym(a.update_appstream_full_sync, "flatpak_installation_update_appstream_full_sync");
        sym(a.get_remote_by_name, "flatpak_installation_get_remote_by_name");
        sym(a.remote_new_from_file, "flatpak_remote_new_from_file");
        sym(a.add_remote, "flatpak_installation_add_remote");
        sym(a.ref_get_name, "flatpak_ref_get_name");
        sym(a.ref_format_ref, "flatpak_ref_format_ref");
        sym(a.installed_ref_get_appdata_name, "flatpak_installed_ref_get_appdata_name");
        sym(a.installed_ref_get_appdata_version, "flatpak_installed_ref_get_appdata_version");
        sym(a.installed_ref_get_origin, "flatpak_installed_ref_get_origin");
        sym(a.installed_ref_get_installed_size, "flatpak_installed_ref_get_installed_size");
        sym(a.transaction_new_for_installation, "flatpak_transaction_new_for_installation");
        sym(a.transaction_add_install, "flatpak_transaction_add_install");
        sym(a.transaction_add_uninstall, "flatpak_transaction_add_uninstall");
        sym(a.transaction_add_update, "flatpak_transaction_add_update");
        sym(a.transaction_add_default_dependency_sources, "flatpak_transaction_add_default_dependency_sources");
        sym(a.transaction_run, "flatpak_transaction_run");
        sym(a.transaction_get_operations, "flatpak_transaction_get_operations");
        sym(a.progress_get_progress, "flatpak_transaction_progress_get_progress");
        sym(a.progress_get_status, "flatpak_transaction_progress_get_status");
        sym(a.progress_set_update_frequency, "flatpak_transaction_progress_set_update_frequency");
        sym(a.operation_get_ref, "flatpak_transaction_operation_get_ref");
        sym(a.operation_get_operation_type, "flatpak_transaction_operation_get_operation_type");
        if (ok)
            a.handle = h;
    });
    return a.handle ? &a : nullptr;
}

std::string takeError(Api* a, GError*& e)
{
    std::string m = e && e->message ? e->message : "unknown error";
    if (e)
        a->g_error_free(e);
    e = nullptr;
    return m;
}

// A thread-default main context for the calls of this scope (libflatpak dispatches on it).
struct ContextScope
{
    Api* a;
    void* context;
    explicit ContextScope(Api* api) : a(api), context(api->g_main_context_new()) { a->g_main_context_push_thread_default(context); }
    ~ContextScope()
    {
        a->g_main_context_pop_thread_default(context);
        a->g_main_context_unref(context);
    }
};

std::string appIdOf(const std::string& ref)
{
    const size_t a = ref.find('/');
    const size_t b = a == std::string::npos ? a : ref.find('/', a + 1);
    return a == std::string::npos || b == std::string::npos ? ref : ref.substr(a + 1, b - a - 1);
}

void collect(Api* a, void* inst, bool system, GPtrArray* refs, std::vector<Installed>& out)
{
    if (!refs)
        return;
    for (unsigned i = 0; i < refs->len; ++i) {
        void* r = refs->pdata[i];
        Installed item;
        char* formatted = a->ref_format_ref(r);
        item.ref = formatted ? formatted : "";
        a->g_free(formatted);
        item.id = a->ref_get_name(r) ? a->ref_get_name(r) : appIdOf(item.ref);
        const char* n = a->installed_ref_get_appdata_name(r);
        item.name = n ? n : "";
        const char* v = a->installed_ref_get_appdata_version(r);
        item.version = v ? v : "";
        const char* o = a->installed_ref_get_origin(r);
        item.origin = o ? o : "";
        item.size = a->installed_ref_get_installed_size(r);
        item.system = system;
        out.push_back(std::move(item));
    }
    (void)inst;
    a->g_ptr_array_unref(refs);
}

} // namespace

bool available()
{
    return api() != nullptr;
}

std::vector<Installed> listInstalled()
{
    std::vector<Installed> out;
    Api* a = api();
    if (!a)
        return out;
    ContextScope scope(a);
    for (bool system : {false, true}) {
        GError* e = nullptr;
        void* inst = system ? a->installation_new_system(nullptr, &e) : a->installation_new_user(nullptr, &e);
        if (!inst) {
            takeError(a, e);
            continue;
        }
        collect(a, inst, system, a->list_installed_refs_by_kind(inst, 0 /* FLATPAK_REF_KIND_APP */, nullptr, &e), out);
        if (e)
            takeError(a, e);
        a->g_object_unref(inst);
    }
    return out;
}

std::vector<Installed> listUpdates(std::string* error)
{
    std::vector<Installed> out;
    Api* a = api();
    if (!a)
        return out;
    ContextScope scope(a);
    for (bool system : {false, true}) {
        GError* e = nullptr;
        void* inst = system ? a->installation_new_system(nullptr, &e) : a->installation_new_user(nullptr, &e);
        if (!inst) {
            takeError(a, e);
            continue;
        }
        GPtrArray* refs = a->list_installed_refs_for_update(inst, nullptr, &e);
        if (!refs && e) {
            const std::string m = takeError(a, e);
            if (error)
                *error = m;
        }
        collect(a, inst, system, refs, out);
        a->g_object_unref(inst);
    }
    return out;
}

bool ensureUserRemote(const std::string& flatpakrepo, std::string* error)
{
    Api* a = api();
    if (!a)
        return false;
    ContextScope scope(a);
    GError* e = nullptr;
    void* inst = a->installation_new_user(nullptr, &e);
    if (!inst) {
        const std::string m = takeError(a, e);
        if (error) *error = m;
        return false;
    }
    bool ok = true;
    if (void* existing = a->get_remote_by_name(inst, "flathub", nullptr, &e)) {
        a->g_object_unref(existing);
    } else {
        takeError(a, e);
        FILE* f = std::fopen(flatpakrepo.c_str(), "rb");
        std::string data;
        if (f) {
            char buf[4096];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof buf, f)) > 0)
                data.append(buf, n);
            std::fclose(f);
        }
        void* bytes = a->g_bytes_new(data.data(), data.size());
        void* remote = data.empty() ? nullptr : a->remote_new_from_file("flathub", bytes, &e);
        a->g_bytes_unref(bytes);
        if (!remote) {
            const std::string m = data.empty() ? "cannot read " + flatpakrepo : takeError(a, e);
            if (error) *error = m;
            ok = false;
        } else {
            ok = a->add_remote(inst, remote, 1 /* if_needed */, nullptr, &e);
            if (!ok) {
                const std::string m = takeError(a, e);
                if (error) *error = m;
            }
            a->g_object_unref(remote);
        }
    }
    a->g_object_unref(inst);
    return ok;
}

bool updateAppstream(const std::string& remote, std::string* error)
{
    Api* a = api();
    if (!a)
        return false;
    ContextScope scope(a);
    GError* e = nullptr;
    void* inst = a->installation_new_user(nullptr, &e);
    if (!inst) {
        const std::string m = takeError(a, e);
        if (error) *error = m;
        return false;
    }
    gboolean changed = 0;
    const bool ok = a->update_appstream_full_sync(inst, remote.c_str(), nullptr, nullptr, nullptr, &changed, nullptr, &e);
    if (!ok) {
        const std::string m = takeError(a, e);
        if (error) *error = m;
    }
    a->g_object_unref(inst);
    return ok;
}

namespace {

struct RunState
{
    Api* a;
    const std::function<void(int, const std::string&)>* progress;
    int total = 1;
    int index = 0;
    std::string error;
    std::atomic<bool>* cancel;
    void* cancellable;
};

void onProgressChanged(void* progress, void* data)
{
    auto* s = static_cast<RunState*>(data);
    if (s->cancel && s->cancel->load())
        s->a->g_cancellable_cancel(s->cancellable);
    const int p = s->a->progress_get_progress(progress);
    char* status = s->a->progress_get_status(progress);
    const int overall = ((s->index - 1) * 100 + std::max(0, std::min(100, p))) / std::max(1, s->total);
    (*s->progress)(overall, status ? status : "");
    s->a->g_free(status);
}

void onNewOperation(void*, void*, void* progress, void* data)
{
    auto* s = static_cast<RunState*>(data);
    ++s->index;
    s->a->progress_set_update_frequency(progress, 250);
    s->a->g_signal_connect_data(progress, "changed", reinterpret_cast<GCallback>(&onProgressChanged), s, nullptr, 0);
    onProgressChanged(progress, data);
}

gboolean onReady(void* transaction, void* data)
{
    auto* s = static_cast<RunState*>(data);
    GList* ops = s->a->transaction_get_operations(transaction);
    int n = 0;
    for (GList* l = ops; l; l = l->next)
        ++n;
    s->total = std::max(1, n);
    s->a->g_list_free_full(ops, s->a->g_object_unref);
    return 1;
}

gboolean onOperationError(void*, void* op, GError* error, int details, void* data)
{
    auto* s = static_cast<RunState*>(data);
    // FLATPAK_TRANSACTION_ERROR_DETAILS_NON_FATAL = 1
    if (details & 1)
        return 1;
    const char* ref = s->a->operation_get_ref(op);
    s->error = std::string(ref ? ref : "") + ": " + (error && error->message ? error->message : "failed");
    return 0;
}

gboolean onAddNewRemote(void*, int, const char*, const char*, const char*, void*)
{
    return 0;
}

int onChooseRemote(void*, const char*, const char*, const char**, void*)
{
    return 0;
}

} // namespace

bool run(Op op, const std::vector<std::string>& refs, bool system, const std::string& remote,
         const std::function<void(int, const std::string&)>& progress, std::atomic<bool>* cancel, std::string* error)
{
    Api* a = api();
    if (!a) {
        if (error) *error = "Flatpak is not installed.";
        return false;
    }
    ContextScope scope(a);
    GError* e = nullptr;
    void* inst = system ? a->installation_new_system(nullptr, &e) : a->installation_new_user(nullptr, &e);
    if (!inst) {
        const std::string m = takeError(a, e);
        if (error) *error = m;
        return false;
    }
    void* t = a->transaction_new_for_installation(inst, nullptr, &e);
    if (!t) {
        const std::string m = takeError(a, e);
        if (error) *error = m;
        a->g_object_unref(inst);
        return false;
    }
    a->transaction_add_default_dependency_sources(t);
    bool ok = true;
    for (const std::string& ref : refs) {
        if (op == Op::Install) ok = a->transaction_add_install(t, remote.c_str(), ref.c_str(), nullptr, &e);
        else if (op == Op::Remove) ok = a->transaction_add_uninstall(t, ref.c_str(), &e);
        else ok = a->transaction_add_update(t, ref.c_str(), nullptr, nullptr, &e);
        if (!ok)
            break;
    }
    RunState state {a, &progress, 1, 0, {}, cancel, a->g_cancellable_new()};
    if (ok) {
        a->g_signal_connect_data(t, "new-operation", reinterpret_cast<GCallback>(&onNewOperation), &state, nullptr, 0);
        a->g_signal_connect_data(t, "ready", reinterpret_cast<GCallback>(&onReady), &state, nullptr, 0);
        a->g_signal_connect_data(t, "operation-error", reinterpret_cast<GCallback>(&onOperationError), &state, nullptr, 0);
        a->g_signal_connect_data(t, "add-new-remote", reinterpret_cast<GCallback>(&onAddNewRemote), &state, nullptr, 0);
        a->g_signal_connect_data(t, "choose-remote-for-ref", reinterpret_cast<GCallback>(&onChooseRemote), &state, nullptr, 0);
        ok = a->transaction_run(t, state.cancellable, &e);
    }
    if (!ok && error) {
        const std::string m = e ? takeError(a, e) : std::string();
        *error = !state.error.empty() ? state.error : m;
    } else if (e) {
        takeError(a, e);
    }
    if (ok)
        progress(100, "");
    a->g_object_unref(state.cancellable);
    a->g_object_unref(t);
    a->g_object_unref(inst);
    return ok;
}

} // namespace store::flatpak
