// org.freedesktop.FileManager1: what other apps call to show a file in its folder ("Show in Folder" for a
// download in a browser, "Reveal in File Manager" in an editor, the portal's OpenDirectory for sandboxed
// apps). Answered by Files, so those land in Files, not in a file manager of another desktop that D-Bus
// would otherwise start (/usr/share/dbus-1/services/org.freedesktop.FileManager1.service).
#include "shell/shell.h"

#include <gio/gio.h>

#include <map>

namespace shell {

namespace {
const char* kFmXml =
    "<node><interface name='org.freedesktop.FileManager1'>"
    "<method name='ShowFolders'><arg type='as' name='URIs' direction='in'/>"
    "<arg type='s' name='StartupId' direction='in'/></method>"
    "<method name='ShowItems'><arg type='as' name='URIs' direction='in'/>"
    "<arg type='s' name='StartupId' direction='in'/></method>"
    "<method name='ShowItemProperties'><arg type='as' name='URIs' direction='in'/>"
    "<arg type='s' name='StartupId' direction='in'/></method>"
    "</interface></node>";

// file:///a/b%20c -> /a/b c; anything else (smb://...) as it is
std::string localPath(const char* uri) {
    if (g_str_has_prefix(uri, "file://")) {
        gchar* f = g_filename_from_uri(uri, nullptr, nullptr);
        std::string p = f ? f : "";
        g_free(f);
        return p;
    }
    return uri;
}
} // namespace

void Shell::startFileManagerService() {
    GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
    if (!bus) return;
    static GDBusNodeInfo* node = g_dbus_node_info_new_for_xml(kFmXml, nullptr);
    static const GDBusInterfaceVTable vtable = {
        [](GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* method, GVariant* p,
           GDBusMethodInvocation* inv, gpointer self) {
            static_cast<Shell*>(self)->fileManagerCall(method, p);
            g_dbus_method_invocation_return_value(inv, nullptr);
        },
        nullptr, nullptr, {}};
    if (!g_dbus_connection_register_object(bus, "/org/freedesktop/FileManager1", node->interfaces[0], &vtable, this,
                                           nullptr, nullptr))
        return;
    // taken from a file manager already holding it if it lets go; else ours as soon as it quits
    g_bus_own_name_on_connection(
        bus, "org.freedesktop.FileManager1", G_BUS_NAME_OWNER_FLAGS_REPLACE,
        [](GDBusConnection*, const gchar*, gpointer) { fprintf(stderr, "[shell] file manager service: on\n"); },
        [](GDBusConnection*, const gchar*, gpointer) {
            fprintf(stderr, "[shell] file manager service: another file manager has it, waiting\n");
        },
        nullptr, nullptr);
}

void Shell::fileManagerCall(const char* method, GVariant* p) {
    std::string m = method;
    GVariantIter* it = nullptr;
    const gchar* startup = nullptr;
    g_variant_get(p, "(as&s)", &it, &startup);
    std::vector<std::string> paths;
    for (const gchar* u; g_variant_iter_loop(it, "&s", &u);) {
        std::string s = localPath(u);
        if (!s.empty()) paths.push_back(s);
    }
    g_variant_iter_free(it);
    if (paths.empty()) return;
    fprintf(stderr, "[shell] file manager: %s %s%s\n", method, paths[0].c_str(), paths.size() > 1 ? " ..." : "");
    platform::Surface* from = views_[single_ ? PWall : PDock].surf;
    auto open = [this, from](std::vector<std::string> args) {
        dpy_.activationToken(from, "org.velocityos.files",
                             [args](std::string token) { sphere::launch("files", args, token); });
    };
    if (m == "ShowItemProperties") {
        for (const auto& s : paths) open({"--info", s});
    } else if (m == "ShowFolders") {
        for (const auto& s : paths) open({s});
    } else {
        // one window per folder, with every item of it selected
        std::map<std::string, std::vector<std::string>> byFolder;
        for (const auto& s : paths) {
            size_t slash = s.find_last_of('/');
            byFolder[slash == std::string::npos ? s : s.substr(0, std::max<size_t>(slash, 1))].push_back(s);
        }
        for (auto& [dir, items] : byFolder) open(items);
    }
}

} // namespace shell
