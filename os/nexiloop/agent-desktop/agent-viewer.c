/* nexiloop Agent Desktop viewer: shows the Agent Desktop in a normal window, read only.
 *
 *   nexiloop-agent-viewer RUNDIR CLI
 *
 * RUNDIR is the Agent Desktop's runtime folder ($XDG_RUNTIME_DIR/nexiloop-agent), where its
 * compositor writes a picture of itself on every change ("frame", see agent-input.c). The viewer
 * draws that picture and nothing goes back: no pointer, keyboard or clipboard of the user's ever
 * reaches the Agent Desktop. A bar on top carries the Agent badge and the controls, which run the
 * CLI (nexiloop-agent-desktop pause|resume|reset|stop) as the user.
 *
 * The picture is written by the sandbox, so it is read with care: no symlinks, a regular file,
 * a header that must match the file's size, and bounded dimensions. */
#define _GNU_SOURCE
#include <cairo/cairo.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"

#define BAR 46
enum { B_PAUSE, B_RESET, B_STOP, B_COUNT };

struct buffer { struct wl_buffer *wl; void *data; size_t size; int w, h; bool busy; };

static struct {
    struct wl_display *display;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct wl_seat *seat;
    struct wl_pointer *pointer;
    struct xdg_wm_base *wm;
    struct zxdg_decoration_manager_v1 *decorations;
    struct wl_surface *surface;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *toplevel;
    struct buffer buffers[2];
    int width, height, pending_w, pending_h;
    bool configured, closed, dirty;
    const char *rundir, *ctldir_paused, *cli;
    char frame_path[4200], paused_path[4200];
    cairo_surface_t *picture; /* the last good picture */
    uint64_t seq;
    bool paused, running, busy_action;
    double px, py;
    int hover;
    struct { double x, y, w, h; } buttons[B_COUNT];
} v = { .width = 1024, .height = 640 + BAR, .hover = -1 };

static int shm_file(size_t size)
{
    int fd = memfd_create("nexiloop-agent-viewer", MFD_CLOEXEC);
    if (fd >= 0 && ftruncate(fd, (off_t)size) == 0)
        return fd;
    if (fd >= 0)
        close(fd);
    return -1;
}

static void buffer_release(void *data, struct wl_buffer *wl) { (void)wl; ((struct buffer *)data)->busy = false; }
static const struct wl_buffer_listener buffer_listener = { buffer_release };

static struct buffer *get_buffer(int w, int h)
{
    for (int i = 0; i < 2; ++i) {
        struct buffer *b = &v.buffers[i];
        if (b->busy)
            continue;
        if (b->wl && (b->w != w || b->h != h)) {
            wl_buffer_destroy(b->wl);
            munmap(b->data, b->size);
            b->wl = NULL;
        }
        if (!b->wl) {
            size_t size = (size_t)w * h * 4;
            int fd = shm_file(size);
            if (fd < 0)
                return NULL;
            b->data = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            if (b->data == MAP_FAILED) { close(fd); return NULL; }
            struct wl_shm_pool *pool = wl_shm_create_pool(v.shm, fd, (int32_t)size);
            b->wl = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, WL_SHM_FORMAT_XRGB8888);
            wl_shm_pool_destroy(pool);
            close(fd);
            wl_buffer_add_listener(b->wl, &buffer_listener, b);
            b->size = size; b->w = w; b->h = h;
        }
        return b;
    }
    return NULL;
}

/* Loads the newest picture; keeps the previous one if this one is not right. */
static void load_picture(void)
{
    int fd = open(v.frame_path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    struct stat st;
    uint32_t head[8];
    if (fd < 0)
        return;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || read(fd, head, sizeof head) != (ssize_t)sizeof head
        || memcmp(head, "NXAF", 4) != 0 || head[1] != 1) {
        close(fd);
        return;
    }
    uint32_t w = head[2], h = head[3], stride = head[4];
    uint64_t seq;
    memcpy(&seq, &head[6], 8);
    if (w == 0 || h == 0 || w > 8192 || h > 8192 || stride != w * 4
        || (uint64_t)st.st_size != 32 + (uint64_t)stride * h || seq == v.seq) {
        close(fd);
        return;
    }
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, (int)w, (int)h);
    if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS || cairo_image_surface_get_stride(s) != (int)stride) {
        cairo_surface_destroy(s);
        close(fd);
        return;
    }
    cairo_surface_flush(s);
    unsigned char *dst = cairo_image_surface_get_data(s);
    size_t want = (size_t)stride * h, got = 0;
    while (got < want) {
        ssize_t n = read(fd, dst + got, want - got);
        if (n <= 0)
            break;
        got += (size_t)n;
    }
    close(fd);
    if (got != want) {
        cairo_surface_destroy(s);
        return;
    }
    cairo_surface_mark_dirty(s);
    if (v.picture)
        cairo_surface_destroy(v.picture);
    v.picture = s;
    v.seq = seq;
    v.dirty = true;
}

static void forget_picture(void)
{
    if (v.picture)
        cairo_surface_destroy(v.picture);
    v.picture = NULL;
    v.seq = 0;
    v.dirty = true;
}

static void refresh_state(void)
{
    struct stat st;
    bool paused = access(v.paused_path, F_OK) == 0;
    bool running = lstat(v.frame_path, &st) == 0 || access(v.rundir, F_OK) == 0;
    if (!running && v.picture)
        forget_picture();
    if (paused != v.paused || running != v.running) {
        v.paused = paused;
        v.running = running;
        v.dirty = true;
    }
}

static void rounded(cairo_t *cr, double x, double y, double w, double h, double r)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -1.5708, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, 1.5708);
    cairo_arc(cr, x + r, y + h - r, r, 1.5708, 3.14159);
    cairo_arc(cr, x + r, y + r, r, 3.14159, 4.71239);
    cairo_close_path(cr);
}

static void draw(void)
{
    if (!v.configured)
        return;
    struct buffer *b = get_buffer(v.width, v.height);
    if (!b) {
        v.dirty = true;
        return;
    }
    cairo_surface_t *target = cairo_image_surface_create_for_data(b->data, CAIRO_FORMAT_RGB24, v.width, v.height,
                                                                  v.width * 4);
    cairo_t *cr = cairo_create(target);
    /* The picture area. */
    cairo_set_source_rgb(cr, 0.07, 0.08, 0.10);
    cairo_paint(cr);
    if (v.picture) {
        int pw = cairo_image_surface_get_width(v.picture), ph = cairo_image_surface_get_height(v.picture);
        double aw = v.width, ah = v.height - BAR, s = aw / pw < ah / ph ? aw / pw : ah / ph;
        double ox = (aw - pw * s) / 2, oy = BAR + (ah - ph * s) / 2;
        cairo_save(cr);
        cairo_translate(cr, ox, oy);
        cairo_scale(cr, s, s);
        cairo_set_source_surface(cr, v.picture, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), s < 1 ? CAIRO_FILTER_GOOD : CAIRO_FILTER_BILINEAR);
        cairo_paint(cr);
        cairo_restore(cr);
        if (v.paused) {
            cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
            cairo_rectangle(cr, 0, BAR, v.width, v.height - BAR);
            cairo_fill(cr);
        }
    } else {
        cairo_set_source_rgb(cr, 0.6, 0.62, 0.66);
        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 15);
        const char *t = v.running ? "Starting the Agent Desktop..." : "The Agent Desktop is not running";
        cairo_text_extents_t e;
        cairo_text_extents(cr, t, &e);
        cairo_move_to(cr, (v.width - e.width) / 2, BAR + (v.height - BAR) / 2.0);
        cairo_show_text(cr, t);
    }
    /* The bar: the Agent badge, what state it is in, and the controls. */
    cairo_set_source_rgb(cr, 0.11, 0.12, 0.15);
    cairo_rectangle(cr, 0, 0, v.width, BAR);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.20, 0.21, 0.25);
    cairo_rectangle(cr, 0, BAR - 1, v.width, 1);
    cairo_fill(cr);
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 12);
    cairo_text_extents_t e;
    cairo_text_extents(cr, "AGENT", &e);
    double bw = e.x_advance + 34;
    rounded(cr, 12, 11, bw, 24, 12);
    cairo_set_source_rgb(cr, 0.49, 0.30, 0.98);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_arc(cr, 26, 23, 4, 0, 6.2832);  /* a dot: live */
    if (!v.running)
        cairo_set_source_rgb(cr, 0.65, 0.65, 0.65);
    else if (v.paused)
        cairo_set_source_rgb(cr, 1.0, 0.78, 0.25);
    else
        cairo_set_source_rgb(cr, 0.35, 0.95, 0.55);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_move_to(cr, 36, 27.5);
    cairo_show_text(cr, "AGENT");
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 13);
    cairo_set_source_rgb(cr, 0.78, 0.80, 0.85);
    cairo_move_to(cr, 12 + bw + 12, 28);
    cairo_show_text(cr, !v.running ? "Stopped" : v.paused ? "Paused \xc2\xb7 isolated \xc2\xb7 view only"
                                                          : "Isolated \xc2\xb7 view only");
    static const char *labels[B_COUNT] = { "Pause", "Reset", "Stop" };
    double x = v.width - 12;
    cairo_set_font_size(cr, 13);
    for (int i = B_COUNT - 1; i >= 0; --i) {
        const char *label = i == B_PAUSE && !v.running ? "Start" :
                            i == B_PAUSE && v.paused ? "Resume" : labels[i];
        cairo_text_extents(cr, label, &e);
        double w = e.x_advance + 26;
        x -= w;
        v.buttons[i].x = x; v.buttons[i].y = 9; v.buttons[i].w = w; v.buttons[i].h = 28;
        rounded(cr, x, 9, w, 28, 8);
        if (i == B_STOP)
            cairo_set_source_rgb(cr, v.hover == i ? 0.80 : 0.68, 0.20, 0.22);
        else
            cairo_set_source_rgb(cr, v.hover == i ? 0.30 : 0.22, v.hover == i ? 0.31 : 0.23, v.hover == i ? 0.36 : 0.28);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_move_to(cr, x + 13, 28);
        cairo_show_text(cr, label);
        x -= 8;
    }
    cairo_destroy(cr);
    cairo_surface_destroy(target);
    wl_surface_attach(v.surface, b->wl, 0, 0);
    wl_surface_damage_buffer(v.surface, 0, 0, v.width, v.height);
    wl_surface_commit(v.surface);
    b->busy = true;
    v.dirty = false;
}

static void run_cli(const char *a, const char *b)
{
    pid_t pid = fork();
    if (pid == 0) {
        signal(SIGCHLD, SIG_DFL);  /* so the first step can be waited for */
        setsid();
        if (b) {  /* two steps, one after the other */
            pid_t first = fork();
            if (first == 0) { execlp(v.cli, v.cli, a, (char *)NULL); _exit(127); }
            while (waitpid(first, NULL, 0) < 0 && errno == EINTR) {}
            execlp(v.cli, v.cli, b, "--no-viewer", (char *)NULL);
        } else {
            execlp(v.cli, v.cli, a, (char *)NULL);
        }
        _exit(127);
    }
}

static void clicked(int button)
{
    switch (button) {
    case B_PAUSE: run_cli(!v.running ? "start" : v.paused ? "resume" : "pause", NULL); break;
    case B_RESET: run_cli("reset", "start"); forget_picture(); break;
    case B_STOP: run_cli("stop", NULL); v.closed = true; break;
    }
    v.dirty = true;
}

static int hit(double x, double y)
{
    for (int i = 0; i < B_COUNT; ++i)
        if (x >= v.buttons[i].x && x < v.buttons[i].x + v.buttons[i].w && y >= v.buttons[i].y && y < v.buttons[i].y + v.buttons[i].h)
            return i;
    return -1;
}

static void p_enter(void *d, struct wl_pointer *p, uint32_t s, struct wl_surface *su, wl_fixed_t x, wl_fixed_t y)
{ (void)d; (void)p; (void)s; (void)su; v.px = wl_fixed_to_double(x); v.py = wl_fixed_to_double(y); }
static void p_leave(void *d, struct wl_pointer *p, uint32_t s, struct wl_surface *su)
{ (void)d; (void)p; (void)s; (void)su; if (v.hover != -1) { v.hover = -1; v.dirty = true; } }
static void p_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x, wl_fixed_t y)
{
    (void)d; (void)p; (void)t;
    v.px = wl_fixed_to_double(x); v.py = wl_fixed_to_double(y);
    int h = hit(v.px, v.py);
    if (h != v.hover) { v.hover = h; v.dirty = true; }
}
static void p_button(void *d, struct wl_pointer *p, uint32_t serial, uint32_t t, uint32_t button, uint32_t state)
{
    (void)d; (void)p; (void)t;
    if (button != BTN_LEFT || state != WL_POINTER_BUTTON_STATE_PRESSED)
        return;
    int h = hit(v.px, v.py);
    if (h >= 0)
        clicked(h);
    else if (v.py < BAR && v.seat)
        xdg_toplevel_move(v.toplevel, v.seat, serial);  /* the bar moves the window */
    /* Clicks on the picture go nowhere: the viewer is view only. */
}
static void p_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t a, wl_fixed_t val) { (void)d; (void)p; (void)t; (void)a; (void)val; }
static void p_frame(void *d, struct wl_pointer *p) { (void)d; (void)p; }
static void p_axis_source(void *d, struct wl_pointer *p, uint32_t s) { (void)d; (void)p; (void)s; }
static void p_axis_stop(void *d, struct wl_pointer *p, uint32_t t, uint32_t a) { (void)d; (void)p; (void)t; (void)a; }
static void p_axis_discrete(void *d, struct wl_pointer *p, uint32_t a, int32_t s) { (void)d; (void)p; (void)a; (void)s; }
static const struct wl_pointer_listener pointer_listener = {
    p_enter, p_leave, p_motion, p_button, p_axis, p_frame, p_axis_source, p_axis_stop, p_axis_discrete, NULL, NULL,
};

static void seat_caps(void *d, struct wl_seat *seat, uint32_t caps)
{
    (void)d;
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !v.pointer) {
        v.pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(v.pointer, &pointer_listener, NULL);
    }
}
static void seat_name(void *d, struct wl_seat *s, const char *n) { (void)d; (void)s; (void)n; }
static const struct wl_seat_listener seat_listener = { seat_caps, seat_name };

static void wm_ping(void *d, struct xdg_wm_base *wm, uint32_t serial) { (void)d; xdg_wm_base_pong(wm, serial); }
static const struct xdg_wm_base_listener wm_listener = { wm_ping };

static void xs_configure(void *d, struct xdg_surface *s, uint32_t serial)
{
    (void)d;
    xdg_surface_ack_configure(s, serial);
    if (v.pending_w > 0 && v.pending_h > 0) {
        v.width = v.pending_w;
        v.height = v.pending_h < BAR + 60 ? BAR + 60 : v.pending_h;
    }
    v.configured = true;
    v.dirty = true;
}
static const struct xdg_surface_listener xs_listener = { xs_configure };

static void top_configure(void *d, struct xdg_toplevel *t, int32_t w, int32_t h, struct wl_array *states)
{ (void)d; (void)t; (void)states; v.pending_w = w; v.pending_h = h; }
static void top_close(void *d, struct xdg_toplevel *t) { (void)d; (void)t; v.closed = true; }
static void top_bounds(void *d, struct xdg_toplevel *t, int32_t w, int32_t h) { (void)d; (void)t; (void)w; (void)h; }
static void top_caps(void *d, struct xdg_toplevel *t, struct wl_array *c) { (void)d; (void)t; (void)c; }
static const struct xdg_toplevel_listener top_listener = { top_configure, top_close, top_bounds, top_caps };

static void global(void *d, struct wl_registry *r, uint32_t name, const char *iface, uint32_t version)
{
    (void)d;
    if (!strcmp(iface, wl_compositor_interface.name))
        v.compositor = wl_registry_bind(r, name, &wl_compositor_interface, 4);
    else if (!strcmp(iface, wl_shm_interface.name))
        v.shm = wl_registry_bind(r, name, &wl_shm_interface, 1);
    else if (!strcmp(iface, wl_seat_interface.name) && !v.seat) {
        v.seat = wl_registry_bind(r, name, &wl_seat_interface, version < 5 ? version : 5);
        wl_seat_add_listener(v.seat, &seat_listener, NULL);
    } else if (!strcmp(iface, xdg_wm_base_interface.name)) {
        v.wm = wl_registry_bind(r, name, &xdg_wm_base_interface, version < 4 ? version : 4);
        xdg_wm_base_add_listener(v.wm, &wm_listener, NULL);
    } else if (!strcmp(iface, zxdg_decoration_manager_v1_interface.name))
        v.decorations = wl_registry_bind(r, name, &zxdg_decoration_manager_v1_interface, 1);
}
static void global_remove(void *d, struct wl_registry *r, uint32_t name) { (void)d; (void)r; (void)name; }
static const struct wl_registry_listener registry_listener = { global, global_remove };

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: nexiloop-agent-viewer RUNDIR CLI\n");
        return 2;
    }
    signal(SIGCHLD, SIG_IGN);  /* the CLI runs are not waited for */
    v.rundir = argv[1];
    v.cli = argv[2];
    snprintf(v.frame_path, sizeof v.frame_path, "%s/frame", v.rundir);
    snprintf(v.paused_path, sizeof v.paused_path, "%s-ctl/paused", v.rundir);
    v.display = wl_display_connect(NULL);
    if (!v.display) {
        fprintf(stderr, "nexiloop-agent-viewer: no Wayland display\n");
        return 1;
    }
    struct wl_registry *registry = wl_display_get_registry(v.display);
    wl_registry_add_listener(registry, &registry_listener, NULL);
    wl_display_roundtrip(v.display);
    if (!v.compositor || !v.shm || !v.wm) {
        fprintf(stderr, "nexiloop-agent-viewer: the compositor lacks wl_shm or xdg-shell\n");
        return 1;
    }
    v.surface = wl_compositor_create_surface(v.compositor);
    v.xdg_surface = xdg_wm_base_get_xdg_surface(v.wm, v.surface);
    xdg_surface_add_listener(v.xdg_surface, &xs_listener, NULL);
    v.toplevel = xdg_surface_get_toplevel(v.xdg_surface);
    xdg_toplevel_add_listener(v.toplevel, &top_listener, NULL);
    xdg_toplevel_set_title(v.toplevel, "Agent Desktop");
    xdg_toplevel_set_app_id(v.toplevel, "nexiloop-agent-desktop");
    xdg_toplevel_set_min_size(v.toplevel, 480, 300 + BAR);
    if (v.decorations) {
        struct zxdg_toplevel_decoration_v1 *deco = zxdg_decoration_manager_v1_get_toplevel_decoration(v.decorations, v.toplevel);
        zxdg_toplevel_decoration_v1_set_mode(deco, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
    }
    wl_surface_commit(v.surface);

    int in = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    int watch = -1;
    load_picture();
    refresh_state();
    struct timespec last_state = { 0 };
    while (!v.closed) {
        if (watch < 0 && in >= 0) {
            watch = inotify_add_watch(in, v.rundir, IN_MOVED_TO | IN_CLOSE_WRITE | IN_DELETE_SELF | IN_IGNORED);
            if (watch >= 0)
                load_picture();
        }
        if (v.dirty)
            draw();
        while (wl_display_prepare_read(v.display) != 0)
            wl_display_dispatch_pending(v.display);
        wl_display_flush(v.display);
        struct pollfd fds[2] = { { wl_display_get_fd(v.display), POLLIN, 0 }, { in, POLLIN, 0 } };
        int n = poll(fds, in >= 0 ? 2 : 1, 1000);
        if (n > 0 && (fds[0].revents & POLLIN)) {
            if (wl_display_read_events(v.display) < 0)
                break;
        } else {
            wl_display_cancel_read(v.display);
        }
        if (wl_display_dispatch_pending(v.display) < 0)
            break;
        if (in >= 0 && n > 0 && (fds[1].revents & POLLIN)) {
            char events[4096];
            ssize_t len;
            bool picture = false;
            while ((len = read(in, events, sizeof events)) > 0)
                for (char *p = events; p < events + len;) {
                    struct inotify_event *e = (struct inotify_event *)p;
                    if (e->mask & (IN_IGNORED | IN_DELETE_SELF)) {
                        watch = -1;  /* stopped or restarted: watch the new folder */
                        forget_picture();
                        refresh_state();
                    } else if (e->len && !strcmp(e->name, "frame"))
                        picture = true;
                    p += sizeof *e + e->len;
                }
            if (picture)
                load_picture();
        }
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (now.tv_sec != last_state.tv_sec) {  /* about once a second: paused, stopped, restarted */
            last_state = now;
            refresh_state();
            if (watch < 0)
                load_picture();
        }
    }
    wl_display_disconnect(v.display);
    return 0;
}
