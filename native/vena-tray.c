/*
 * vena-tray — StatusNotifierItem tray helper for Vena.
 *
 * The helper registers a tray icon through libayatana-appindicator (SNI +
 * com.canonical.dbusmenu) and sends tiny text commands to the running Vena
 * GUI through a control file. The GUI polls that file and acts on it.
 *
 * Commands: "show", "proxy", "quit".
 */
#include <gtk/gtk.h>
#include <gio/gio.h>
#include <glib-unix.h>
#include <libayatana-appindicator/app-indicator.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static char control_path[4096];
static char tray_control_path[4200];
static char icon_path[4096];
static gboolean on_term(gpointer data);
static AppIndicator *indicator = NULL;
static Display *xdpy = NULL;
static Window xroot = 0;
static char *hyprctl_path = NULL;
static gboolean hypr_binds_installed = FALSE;
static char *portal_session = NULL;

static void send_command(const char *cmd) {
    if (!control_path[0]) return;
    int fd = open(control_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return;
    size_t len = strlen(cmd);
    ssize_t off = 0;
    while ((size_t)off < len) {
        ssize_t n = write(fd, cmd + off, len - (size_t)off);
        if (n <= 0) break;
        off += n;
    }
    close(fd);
}

static gboolean check_show_unclaimed(gpointer data) {
    (void)data;
    FILE *f = fopen(control_path, "r");
    if (!f) return G_SOURCE_REMOVE;
    char buf[64] = {0};
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    if (n >= 4 && strncmp(buf, "show", 4) == 0) {
        /* No running Vena consumed the command: launch it. */
        const char *env = getenv("VENA_BIN");
        char *exe = (env && env[0]) ? g_strdup(env) : g_find_program_in_path("vena");
        if (exe) {
            const char *argv[] = { exe, NULL };
            g_spawn_async(NULL, (char **)argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL);
            g_free(exe);
        }
    }
    return G_SOURCE_REMOVE;
}

static void send_show_command(void) {
    send_command("show");
    g_timeout_add(900, check_show_unclaimed, NULL);
}

static void on_show(GtkMenuItem *item, gpointer data) {
    (void)item;
    (void)data;
    send_show_command();
}

static void on_proxy(GtkMenuItem *item, gpointer data) {
    (void)item;
    (void)data;
    send_command("proxy");
}

static void on_quit(GtkMenuItem *item, gpointer data) {
    (void)item;
    (void)data;
    send_command("quit");
    on_term(NULL);
}

static void resolve_default_control(void) {
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    if (xdg && xdg[0]) {
        snprintf(control_path, sizeof(control_path), "%s/vena/control", xdg);
    } else if (home && home[0]) {
        snprintf(control_path, sizeof(control_path), "%s/.vena/control", home);
    } else {
        snprintf(control_path, sizeof(control_path), "/tmp/vena-control");
    }
}

static void resolve_icon(void) {
    const char *env = getenv("VENA_ICON");
    if (env && env[0]) {
        snprintf(icon_path, sizeof(icon_path), "%s", env);
        return;
    }
    const char *candidates[] = {
        "/usr/share/icons/hicolor/scalable/apps/vena.svg",
        "/usr/share/vena/vena.svg",
        "/usr/share/pixmaps/vena.svg",
        "assets/vena.svg",
        "../assets/vena.svg",
        NULL,
    };
    for (int i = 0; candidates[i]; i++) {
        if (access(candidates[i], R_OK) == 0) {
            snprintf(icon_path, sizeof(icon_path), "%s", candidates[i]);
            return;
        }
    }
    const char *home = getenv("HOME");
    if (home && home[0]) {
        char home_icon[4096];
        const char *suffixes[] = {
            "/.local/share/icons/hicolor/scalable/apps/vena.svg",
            "/.nix-profile/share/icons/hicolor/scalable/apps/vena.svg",
            NULL,
        };
        for (int i = 0; suffixes[i]; i++) {
            snprintf(home_icon, sizeof(home_icon), "%s%s", home, suffixes[i]);
            if (access(home_icon, R_OK) == 0) {
                snprintf(icon_path, sizeof(icon_path), "%s", home_icon);
                return;
            }
        }
    }
    icon_path[0] = 0;
}

static void hypr_unbind(const char *keys) {
    if (!hyprctl_path) return;
    const char *argv[] = { hyprctl_path, "keyword", "unbind", keys, NULL };
    g_spawn_sync(NULL, (char **)argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL, NULL, NULL);
}

static void hypr_cleanup(void) {
    if (!hypr_binds_installed || !hyprctl_path) return;
    hypr_unbind("SUPER SHIFT, V");
    hypr_unbind("SUPER SHIFT, P");
    hypr_binds_installed = FALSE;
}

static gboolean on_term(gpointer data) {
    (void)data;
    hypr_cleanup();
    if (xdpy) {
        XCloseDisplay(xdpy);
        xdpy = NULL;
    }
    gtk_main_quit();
    return G_SOURCE_REMOVE;
}

static gboolean check_tray_quit(gpointer data) {
    (void)data;
    if (!tray_control_path[0]) return G_SOURCE_REMOVE;
    FILE *f = fopen(tray_control_path, "r");
    if (!f) return G_SOURCE_CONTINUE;
    char buf[64] = {0};
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    if (n >= 4 && strncmp(buf, "quit", 4) == 0) {
        remove(tray_control_path);
        on_term(NULL);
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

typedef struct {
    GMainLoop *loop;
    gboolean done;
    gboolean timed_out;
    guint32 response;
    GVariant *results;
} PortalResponseWait;

static char *portal_token_new(void) {
    static unsigned int counter = 0;
    counter++;
    return g_strdup_printf("vena_%d_%u", (int)getpid(), counter);
}

static char *portal_sender_id(GDBusConnection *conn) {
    const char *unique = g_dbus_connection_get_unique_name(conn);
    if (!unique) return g_strdup("unknown");
    const char *p = unique;
    if (*p == ':') p++;
    GString *s = g_string_new(NULL);
    for (; *p; p++) {
        if (g_ascii_isalnum(*p)) g_string_append_c(s, *p);
        else g_string_append_c(s, '_');
    }
    return g_string_free(s, FALSE);
}

static gboolean portal_response_timeout(gpointer data) {
    PortalResponseWait *wait = data;
    if (!wait->done) {
        wait->done = TRUE;
        wait->timed_out = TRUE;
        wait->response = 2;
    }
    if (wait->loop) g_main_loop_quit(wait->loop);
    return G_SOURCE_REMOVE;
}

static void portal_response_signal(GDBusConnection *conn, const gchar *sender_name,
    const gchar *object_path, const gchar *interface_name, const gchar *signal_name,
    GVariant *parameters, gpointer user_data) {
    (void)conn;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    PortalResponseWait *wait = user_data;
    if (!wait || wait->done) return;
    if (!g_variant_is_of_type(parameters, G_VARIANT_TYPE("(ua{sv})"))) return;
    guint32 response = 1;
    GVariant *results = NULL;
    g_variant_get(parameters, "(u@a{sv})", &response, &results);
    wait->response = response;
    if (wait->results) g_variant_unref(wait->results);
    wait->results = results;
    wait->done = TRUE;
    if (wait->loop) g_main_loop_quit(wait->loop);
}

static gboolean portal_call_and_wait(GDBusConnection *conn, const char *method, GVariant *params,
    const char *token, guint32 *response_out, GVariant **results_out) {
    if (response_out) *response_out = 2;
    if (results_out) *results_out = NULL;
    char *sender = portal_sender_id(conn);
    char *request_path = g_strdup_printf(
        "/org/freedesktop/portal/desktop/request/%s/%s", sender, token);
    g_free(sender);
    PortalResponseWait wait = {0};
    wait.loop = g_main_loop_new(NULL, FALSE);
    wait.response = 2;
    guint sub = g_dbus_connection_signal_subscribe(conn, NULL,
        "org.freedesktop.portal.Request", "Response", request_path, NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, portal_response_signal, &wait, NULL);
    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_sync(conn,
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.GlobalShortcuts",
        method, params, G_VARIANT_TYPE("(o)"),
        G_DBUS_CALL_FLAGS_NONE, 5000, NULL, &error);
    gboolean called = reply != NULL;
    if (!reply) {
        g_printerr("vena-tray: %s failed: %s\n", method,
            error ? error->message : "unknown error");
        if (error) g_error_free(error);
    } else {
        g_variant_unref(reply);
        guint timeout = g_timeout_add(5000, portal_response_timeout, &wait);
        g_main_loop_run(wait.loop);
        if (timeout && !wait.timed_out) g_source_remove(timeout);
    }
    if (sub) g_dbus_connection_signal_unsubscribe(conn, sub);
    g_main_loop_unref(wait.loop);
    g_free(request_path);
    if (response_out) *response_out = wait.response;
    if (results_out) *results_out = wait.results;
    else if (wait.results) g_variant_unref(wait.results);
    return called && wait.response == 0;
}

static char *portal_create_session(GDBusConnection *conn) {
    char *token = portal_token_new();
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&options, "{sv}", "handle_token", g_variant_new_string(token));
    g_variant_builder_add(&options, "{sv}", "session_type", g_variant_new_string("desktop"));
    guint32 response = 2;
    GVariant *results = NULL;
    GVariant *params = g_variant_new("(@a{sv})", g_variant_builder_end(&options));
    gboolean ok = portal_call_and_wait(conn, "CreateSession",
        params, token, &response, &results);
    g_free(token);
    char *session = NULL;
    if (ok && results) {
        /* The portal returns session_handle as a string for backwards compatibility. */
        GVariant *value = g_variant_lookup_value(results, "session_handle", NULL);
        if (value) {
            session = g_variant_dup_string(value, NULL);
            g_variant_unref(value);
        }
    }
    if (results) g_variant_unref(results);
    return session;
}

static gboolean portal_bind_shortcuts(GDBusConnection *conn, const char *session) {
    char *token = portal_token_new();
    GVariantBuilder shortcuts;
    g_variant_builder_init(&shortcuts, G_VARIANT_TYPE("a(sa{sv})"));
    GVariantBuilder info;
    g_variant_builder_init(&info, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&info, "{sv}", "description", g_variant_new_string("Show Vena"));
    g_variant_builder_add(&shortcuts, "(s@a{sv})", "show", g_variant_builder_end(&info));
    g_variant_builder_init(&info, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&info, "{sv}", "description", g_variant_new_string("Toggle system proxy"));
    g_variant_builder_add(&shortcuts, "(s@a{sv})", "proxy", g_variant_builder_end(&info));
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&options, "{sv}", "handle_token", g_variant_new_string(token));
    GVariant *params = g_variant_new("(o@a(sa{sv})s@a{sv})", session,
        g_variant_builder_end(&shortcuts), "", g_variant_builder_end(&options));
    guint32 response = 2;
    GVariant *results = NULL;
    gboolean ok = portal_call_and_wait(conn, "BindShortcuts", params, token, &response, &results);
    g_free(token);
    if (results) g_variant_unref(results);
    return ok;
}

static void portal_activated(GDBusConnection *conn, const gchar *sender_name,
    const gchar *object_path, const gchar *interface_name, const gchar *signal_name,
    GVariant *parameters, gpointer user_data) {
    (void)conn;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    (void)user_data;
    if (!g_variant_is_of_type(parameters, G_VARIANT_TYPE("(osta{sv})"))) return;
    gchar *session = NULL;
    gchar *shortcut = NULL;
    guint64 timestamp = 0;
    GVariant *options = NULL;
    g_variant_get(parameters, "(ost@a{sv})", &session, &shortcut, &timestamp, &options);
    if (options) g_variant_unref(options);
    if (session && shortcut && (!portal_session || strcmp(session, portal_session) == 0)) {
        if (strcmp(shortcut, "show") == 0) {
            send_show_command();
        } else if (strcmp(shortcut, "proxy") == 0) {
            send_command("proxy");
        }
    }
    g_free(session);
    g_free(shortcut);
}

static void setup_portal_hotkeys(void) {
    GError *error = NULL;
    GDBusConnection *conn = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
    if (!conn) {
        g_printerr("vena-tray: GlobalShortcuts portal unavailable (no session bus)\n");
        if (error) g_error_free(error);
        return;
    }
    char *session = portal_create_session(conn);
    if (!session) {
        g_printerr("vena-tray: GlobalShortcuts portal is unavailable\n");
        return;
    }
    if (!portal_bind_shortcuts(conn, session)) {
        g_printerr("vena-tray: could not bind GlobalShortcuts portal shortcuts\n");
        g_free(session);
        return;
    }
    portal_session = session;
    guint sub = g_dbus_connection_signal_subscribe(conn, NULL,
        "org.freedesktop.portal.GlobalShortcuts", "Activated", session, NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, portal_activated, NULL, NULL);
    if (!sub) {
        g_printerr("vena-tray: could not listen for GlobalShortcuts portal activations\n");
        g_free(portal_session);
        portal_session = NULL;
        return;
    }
    g_printerr("vena-tray: GlobalShortcuts portal hotkeys registered\n");
}

static void setup_hyprland_hotkeys(void) {
    const char *sig = getenv("HYPRLAND_INSTANCE_SIGNATURE");
    if (!sig || !sig[0]) return;
    hyprctl_path = g_find_program_in_path("hyprctl");
    if (!hyprctl_path) return;
    char *show = g_strdup_printf("SUPER SHIFT, V, exec, sh -c \"printf show > %s\"", control_path);
    char *proxy = g_strdup_printf("SUPER SHIFT, P, exec, sh -c \"printf proxy > %s\"", control_path);
    const char *argv_show[] = { hyprctl_path, "keyword", "bind", show, NULL };
    const char *argv_proxy[] = { hyprctl_path, "keyword", "bind", proxy, NULL };
    g_spawn_sync(NULL, (char **)argv_show, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL, NULL, NULL);
    g_spawn_sync(NULL, (char **)argv_proxy, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL, NULL, NULL);
    g_free(show);
    g_free(proxy);
    hypr_binds_installed = TRUE;
}

static int on_x_error(Display *d, XErrorEvent *e) {
    (void)d;
    /* A hotkey owned by another app must not abort the tray. */
    if (e && e->error_code == BadAccess) return 0;
    return 0;
}

static void grab_hotkey(KeySym sym, unsigned int mods) {
    KeyCode code = XKeysymToKeycode(xdpy, sym);
    if (!code) return;
    unsigned int extras[] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
    for (unsigned i = 0; i < sizeof(extras) / sizeof(extras[0]); i++) {
        XGrabKey(xdpy, code, mods | extras[i], xroot, True, GrabModeAsync, GrabModeAsync);
    }
}

static gboolean on_x_io(GIOChannel *src, GIOCondition cond, gpointer data) {
    (void)src;
    (void)cond;
    (void)data;
    if (!xdpy) return FALSE;
    while (XPending(xdpy)) {
        XEvent ev;
        XNextEvent(xdpy, &ev);
        if (ev.type == KeyPress) {
            KeySym sym = XLookupKeysym(&ev.xkey, 0);
            if (sym == XK_V) {
                send_command("show");
            } else if (sym == XK_P) {
                send_command("proxy");
            }
        }
    }
    return TRUE;
}

static void setup_x11_hotkeys(void) {
    const char *session = getenv("XDG_SESSION_TYPE");
    const char *display = getenv("DISPLAY");
    if (!display || !display[0]) return;
    if (session && strcmp(session, "wayland") == 0) {
        /* Wayland compositors need the GlobalShortcuts portal or a compositor
         * bind; XWayland grabs only work while an X11 window has focus. */
        return;
    }
    xdpy = XOpenDisplay(NULL);
    if (!xdpy) return;
    XSetErrorHandler(on_x_error);
    xroot = DefaultRootWindow(xdpy);
    unsigned int mods = Mod4Mask | ShiftMask;
    grab_hotkey(XK_V, mods);
    grab_hotkey(XK_P, mods);
    XSync(xdpy, False);
    GIOChannel *ch = g_io_channel_unix_new(ConnectionNumber(xdpy));
    g_io_add_watch(ch, G_IO_IN, on_x_io, NULL);
    g_io_channel_unref(ch);
}

int main(int argc, char **argv) {
    const char *control_arg = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--control") == 0 && i + 1 < argc) {
            control_arg = argv[++i];
        } else if (strcmp(argv[i], "--icon") == 0 && i + 1 < argc) {
            snprintf(icon_path, sizeof(icon_path), "%s", argv[++i]);
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("usage: vena-tray [--control PATH] [--icon PATH]\n");
            return 0;
        }
    }
    if (control_arg) {
        snprintf(control_path, sizeof(control_path), "%s", control_arg);
    } else {
        resolve_default_control();
    }
    if (!icon_path[0]) resolve_icon();
    snprintf(tray_control_path, sizeof(tray_control_path), "%s.quit", control_path);
    remove(tray_control_path);

    /* One tray icon per session; the lock file lives next to the control file. */
    char lock_path[4200];
    snprintf(lock_path, sizeof(lock_path), "%s.traylock", control_path);
    int lock_fd = open(lock_path, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (lock_fd >= 0) {
        if (flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
            close(lock_fd);
            return 0;
        }
    }

    gtk_init(&argc, &argv);

    GtkWidget *menu = gtk_menu_new();
    GtkWidget *show = gtk_menu_item_new_with_label("Show Vena");
    GtkWidget *proxy = gtk_menu_item_new_with_label("Toggle system proxy");
    GtkWidget *sep = gtk_separator_menu_item_new();
    GtkWidget *quit = gtk_menu_item_new_with_label("Quit Vena");
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), show);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), proxy);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), quit);
    g_signal_connect(show, "activate", G_CALLBACK(on_show), NULL);
    g_signal_connect(proxy, "activate", G_CALLBACK(on_proxy), NULL);
    g_signal_connect(quit, "activate", G_CALLBACK(on_quit), NULL);
    gtk_widget_show_all(menu);

    indicator = app_indicator_new("vena", "vena", APP_INDICATOR_CATEGORY_APPLICATION_STATUS);
    if (icon_path[0]) {
        app_indicator_set_icon_full(indicator, icon_path, "Vena");
    } else {
        app_indicator_set_icon_full(indicator, "network-transmit-receive", "Vena");
    }
    app_indicator_set_status(indicator, APP_INDICATOR_STATUS_ACTIVE);
    app_indicator_set_title(indicator, "Vena");
    app_indicator_set_menu(indicator, GTK_MENU(menu));
    app_indicator_set_label(indicator, "Vena", "Vena");
    setup_hyprland_hotkeys();
    setup_x11_hotkeys();
    {
        const char *session_type = getenv("XDG_SESSION_TYPE");
        gboolean is_wayland = session_type && strcmp(session_type, "wayland") == 0;
        if (is_wayland && !hypr_binds_installed) {
            setup_portal_hotkeys();
        }
    }

    g_unix_signal_add(SIGTERM, on_term, NULL);
    g_unix_signal_add(SIGINT, on_term, NULL);
    g_timeout_add(150, check_tray_quit, NULL);
    gtk_main();

    if (lock_fd >= 0) close(lock_fd);
    return 0;
}
