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

static void on_show(GtkMenuItem *item, gpointer data) {
    (void)item;
    (void)data;
    send_command("show");
    g_timeout_add(900, check_show_unclaimed, NULL);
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

    g_unix_signal_add(SIGTERM, on_term, NULL);
    g_unix_signal_add(SIGINT, on_term, NULL);
    g_timeout_add(150, check_tray_quit, NULL);
    gtk_main();

    if (lock_fd >= 0) close(lock_fd);
    return 0;
}
