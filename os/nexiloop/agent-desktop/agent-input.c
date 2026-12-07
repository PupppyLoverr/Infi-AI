/* nexiloop Agent Desktop: agent input for the nested Weston.
 *
 * A Weston module (weston --modules=/usr/lib/nexiloop/agent-desktop/agent-input.so) that lets the
 * agent drive the Agent Desktop's pointer and keyboard, as a person would, without touching the
 * user's own desktop. It listens on the Unix socket named by NEXILOOP_AGENT_INPUT (made 0600, so
 * only the user's own processes reach it; the sandboxed apps inside see an empty runtime folder)
 * and takes one command per line, answering "ok" or "error: ...":
 *
 *   move X Y               the pointer to X,Y on the desktop
 *   button left|right|middle down|up
 *   click X Y [left|right|middle]
 *   key CODE down|up       a Linux key code (KEY_A is 30)
 *   tap CODE               down then up
 *   keys CODE [CODE..]     a chord: down in order, then up in reverse
 *   type TEXT              text: US-layout keys for ASCII, and any other character through a
 *                          keymap that puts it on a spare key for that one press
 *   scroll X Y DY [DX]     the wheel at X,Y: DY lines down (negative: up), DX right
 *   copy TEXT              put TEXT on the clipboard ("\n" is a new line)
 *   paste                  what the clipboard holds, as "ok TEXT" ("\n" for new lines)
 *   info                   the seat, pointer position and what has focus
 *   frame                  write the picture of the desktop now (see below)
 *   run<US>ARG<US>ARG...   start a program on this desktop, inside its sandbox (<US> is \x1f, so
 *                          arguments may hold spaces); its output goes to ~/.cache/agent-apps.log
 *
 * The picture: with NEXILOOP_AGENT_FRAME set, every repaint (at most NEXILOOP_AGENT_FPS a second,
 * 8 by default, and none while nothing changes) is written to that file, replaced atomically: a
 * 32-byte header ("NXAF", version 1, width, height, stride, then a 64-bit frame number) and the
 * pixels, XRGB8888, top row first. The user's Agent Desktop viewer shows it in a normal window;
 * it is a picture only, so nothing in the viewer reaches back into the Agent Desktop.
 *
 * Events go to Weston's first seat, the one clients bind, as if they came from its input. Weston
 * finds what is under the pointer among what it last painted, so each command waits (up to 2 s)
 * for a repaint in progress to finish: it then acts on what is on screen, also where painting is
 * slow (a software-rendered host shows the nested desktop at a few frames a second).
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <xkbcommon/xkbcommon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <signal.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

#include <libweston/libweston.h>
#include <wayland-server-core.h>

/* From libweston's backend.h and libweston-internal.h (14.0.2), which are not installed; the
 * functions are exported, as Weston's own backends are modules too. */
void notify_motion_absolute(struct weston_seat *seat, const struct timespec *time, struct weston_coord_global pos);
void notify_button(struct weston_seat *seat, const struct timespec *time, int32_t button,
                   enum wl_pointer_button_state state);
void notify_key(struct weston_seat *seat, const struct timespec *time, uint32_t key, enum wl_keyboard_key_state state,
                enum weston_key_state_update update_state);
void notify_pointer_frame(struct weston_seat *seat);
void weston_seat_init(struct weston_seat *seat, struct weston_compositor *ec, const char *seat_name);
void weston_seat_init_pointer(struct weston_seat *seat);
void notify_axis(struct weston_seat *seat, const struct timespec *time, struct weston_pointer_axis_event *event);
void notify_axis_source(struct weston_seat *seat, uint32_t source);
void weston_seat_update_keymap(struct weston_seat *seat, struct xkb_keymap *keymap);
int weston_seat_init_keyboard(struct weston_seat *seat, struct xkb_keymap *keymap);
/* pixel-formats.h; read_pixels is the first member of libweston-internal.h's struct weston_renderer. */
struct pixel_format_info;
const struct pixel_format_info *pixel_format_get_info(uint32_t format);
typedef int (*read_pixels_func)(struct weston_output *output, const struct pixel_format_info *format, void *pixels,
                                uint32_t x, uint32_t y, uint32_t width, uint32_t height);
#define AGENT_FORMAT_XRGB8888 0x34325258u /* DRM_FORMAT_XRGB8888, 'XR24' */

struct agent_input {
    struct weston_compositor *compositor;
    struct weston_seat *own_seat;  /* the compositor releases it with its seats */
    int listen_fd;
    char path[108];
    struct wl_event_source *listen_source;
    struct wl_listener destroy;
    struct wl_listener frame;
    int watching_frames;
    unsigned frames;
    /* The picture for the viewer. */
    char frame_path[4096];
    struct wl_listener picture;
    struct weston_output *picture_output;
    struct wl_event_source *picture_timer;
    struct timespec picture_last;
    long picture_interval_ms;
    int picture_pending;
    uint64_t picture_seq;
    uint32_t *pixels;
    size_t pixels_size;
};

struct client {
    struct agent_input *input;
    int fd;
    struct wl_event_source *source;
    struct wl_event_source *timer;  /* waits for a repaint to finish */
    struct timespec waiting_since;
    int waiting;
    char buffer[4096];
    size_t used;
};

static struct weston_seat *seat_of(struct agent_input *input)
{
    struct weston_seat *seat;
    wl_list_for_each(seat, &input->compositor->seat_list, link) {
        if (!seat->pointer_state)
            weston_seat_init_pointer(seat);
        if (!seat->keyboard_state)
            weston_seat_init_keyboard(seat, NULL);
        return seat;
    }
    /* No input of its own (a headless Weston): a seat for the agent. */
    input->own_seat = calloc(1, sizeof *input->own_seat);
    if (!input->own_seat)
        abort();
    weston_seat_init(input->own_seat, input->compositor, "agent");
    weston_seat_init_pointer(input->own_seat);
    weston_seat_init_keyboard(input->own_seat, NULL);
    return input->own_seat;
}

static void now(struct agent_input *input, struct timespec *ts)
{
    weston_compositor_get_time(ts);
    (void)input;
}

static void move_to(struct agent_input *input, double x, double y)
{
    struct weston_seat *seat = seat_of(input);
    struct timespec ts;
    struct weston_coord_global pos;
    now(input, &ts);
    pos.c = weston_coord(x, y);
    notify_motion_absolute(seat, &ts, pos);
    notify_pointer_frame(seat);
}

static int button_code(const char *name)
{
    if (!name || !strcmp(name, "left"))
        return BTN_LEFT;
    if (!strcmp(name, "right"))
        return BTN_RIGHT;
    if (!strcmp(name, "middle"))
        return BTN_MIDDLE;
    return -1;
}

static void press(struct agent_input *input, int button, int down)
{
    struct weston_seat *seat = seat_of(input);
    struct timespec ts;
    now(input, &ts);
    notify_button(seat, &ts, button, down ? WL_POINTER_BUTTON_STATE_PRESSED : WL_POINTER_BUTTON_STATE_RELEASED);
    notify_pointer_frame(seat);
}

static void key(struct agent_input *input, uint32_t code, int down)
{
    struct weston_seat *seat = seat_of(input);
    struct timespec ts;
    now(input, &ts);
    notify_key(seat, &ts, code, down ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED,
               STATE_UPDATE_AUTOMATIC);
}

/* US layout: the key for an ASCII character, and whether it takes Shift. */
static int ascii_key(char c, int *shift)
{
    static const char *lower = "1234567890-=qwertyuiop[]asdfghjkl;'`\\zxcvbnm,./";
    static const char *upper = "!@#$%^&*()_+QWERTYUIOP{}ASDFGHJKL:\"~|ZXCVBNM<>?";
    static const int codes[] = {KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9, KEY_0, KEY_MINUS,
                                KEY_EQUAL, KEY_Q, KEY_W, KEY_E, KEY_R, KEY_T, KEY_Y, KEY_U, KEY_I, KEY_O, KEY_P,
                                KEY_LEFTBRACE, KEY_RIGHTBRACE, KEY_A, KEY_S, KEY_D, KEY_F, KEY_G, KEY_H, KEY_J,
                                KEY_K, KEY_L, KEY_SEMICOLON, KEY_APOSTROPHE, KEY_GRAVE, KEY_BACKSLASH, KEY_Z, KEY_X,
                                KEY_C, KEY_V, KEY_B, KEY_N, KEY_M, KEY_COMMA, KEY_DOT, KEY_SLASH};
    const char *at;
    *shift = 0;
    if (c == ' ')
        return KEY_SPACE;
    if (c == '\n')
        return KEY_ENTER;
    if (c == '\t')
        return KEY_TAB;
    if ((at = strchr(lower, c)) && c)
        return codes[at - lower];
    if ((at = strchr(upper, c)) && c) {
        *shift = 1;
        return codes[at - upper];
    }
    return -1;
}

static void framed(struct wl_listener *listener, void *data)
{
    struct agent_input *input = wl_container_of(listener, input, frame);
    (void)data;
    input->frames++;
}

static struct weston_output *first_output(struct agent_input *input)
{
    struct weston_output *output;
    wl_list_for_each(output, &input->compositor->output_list, link) {
        if (!input->watching_frames) {
            input->frame.notify = framed;
            wl_signal_add(&output->frame_signal, &input->frame);
            input->watching_frames = 1;
        }
        return output;
    }
    return NULL;
}

/* Characters with no key on the US layout get keys of their own: the seat's keymap becomes the US
 * layout plus every such character typed so far, each on a spare keycode (600 and up). It only
 * grows, so an app that applies keymaps late (the toolkit compiles them in the background and
 * then handles the keys it held back) reads each key with a keymap that has it. */
enum { EXTRA_FIRST = 600, EXTRA_MAX = 240 };
static uint32_t extra_codepoints[EXTRA_MAX];
static int extra_count;

static int extra_key(struct agent_input *input, uint32_t codepoint)
{
    struct weston_seat *seat = seat_of(input);
    struct weston_keyboard *keyboard = weston_seat_get_keyboard(seat);
    struct xkb_context *context;
    struct xkb_keymap *keymap;
    char *text, *at, name[64];
    size_t size;
    int slot;
    for (slot = 0; slot < extra_count; ++slot)
        if (extra_codepoints[slot] == codepoint)
            return EXTRA_FIRST + slot - 8;
    if (!keyboard || xkb_utf32_to_keysym(codepoint) == XKB_KEY_NoSymbol)
        return -1;
    if (extra_count == EXTRA_MAX)
        extra_count = 0;  /* starts over; rare */
    extra_codepoints[extra_count++] = codepoint;
    size = 512 + (size_t)extra_count * 96;
    at = text = malloc(size);
    if (!text)
        return -1;
    at += sprintf(at, "xkb_keymap { xkb_keycodes { include \"evdev+aliases(qwerty)\" maximum = %d; ",
                  EXTRA_FIRST + EXTRA_MAX);
    for (int i = 0; i < extra_count; ++i)
        at += sprintf(at, "<AG%03d> = %d; ", i, EXTRA_FIRST + i);
    at += sprintf(at, "}; xkb_types { include \"complete\" }; xkb_compat { include \"complete\" }; "
                      "xkb_symbols { include \"pc+us+inet(evdev)\" ");
    for (int i = 0; i < extra_count; ++i) {
        xkb_keysym_get_name(xkb_utf32_to_keysym(extra_codepoints[i]), name, sizeof name);
        at += sprintf(at, "key <AG%03d> { [ %s ] }; ", i, name);
    }
    sprintf(at, "}; };");
    context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    keymap = context ? xkb_keymap_new_from_string(context, text, XKB_KEYMAP_FORMAT_TEXT_V1, 0) : NULL;
    free(text);
    if (!keymap) {
        --extra_count;
        if (context)
            xkb_context_unref(context);
        return -1;
    }
    weston_seat_update_keymap(seat, keymap);
    xkb_keymap_unref(keymap);
    xkb_context_unref(context);
    return EXTRA_FIRST + extra_count - 1 - 8;
}

static int type_unicode(struct agent_input *input, uint32_t codepoint)
{
    int code = extra_key(input, codepoint);
    if (code < 0)
        return -1;
    key(input, (uint32_t)code, 1);
    key(input, (uint32_t)code, 0);
    return 0;
}

/* The next UTF-8 character of *text, or -1 for a malformed one. */
static int32_t next_codepoint(const char **text)
{
    const unsigned char *p = (const unsigned char *)*text;
    int32_t cp;
    int more;
    if (p[0] < 0x80) { cp = p[0]; more = 0; }
    else if ((p[0] & 0xe0) == 0xc0) { cp = p[0] & 0x1f; more = 1; }
    else if ((p[0] & 0xf0) == 0xe0) { cp = p[0] & 0x0f; more = 2; }
    else if ((p[0] & 0xf8) == 0xf0) { cp = p[0] & 0x07; more = 3; }
    else return -1;
    for (int i = 1; i <= more; ++i) {
        if ((p[i] & 0xc0) != 0x80)
            return -1;
        cp = (cp << 6) | (p[i] & 0x3f);
    }
    *text += more + 1;
    return cp;
}

static void scroll(struct agent_input *input, double dy, double dx)
{
    struct weston_seat *seat = seat_of(input);
    struct timespec ts;
    struct weston_pointer_axis_event event = {0};
    now(input, &ts);
    notify_axis_source(seat, WL_POINTER_AXIS_SOURCE_WHEEL);
    if (dy != 0) {
        event = (struct weston_pointer_axis_event){WL_POINTER_AXIS_VERTICAL_SCROLL, dy * 10.0, true, (int32_t)dy};
        notify_axis(seat, &ts, &event);
    }
    if (dx != 0) {
        event = (struct weston_pointer_axis_event){WL_POINTER_AXIS_HORIZONTAL_SCROLL, dx * 10.0, true, (int32_t)dx};
        notify_axis(seat, &ts, &event);
    }
    notify_pointer_frame(seat);
}

/* "\n" and "\\" in a command line; the clipboard text keeps real new lines. */
static void unescape(char *text)
{
    char *out = text;
    for (; *text; ++text) {
        if (text[0] == '\\' && text[1] == 'n') { *out++ = '\n'; ++text; }
        else if (text[0] == '\\' && text[1] == '\\') { *out++ = '\\'; ++text; }
        else *out++ = *text;
    }
    *out = 0;
}

struct agent_source {
    struct weston_data_source base;
    struct wl_display *display;
    char *text;
};

static void source_accept(struct weston_data_source *source, uint32_t serial, const char *mime_type)
{
    (void)source; (void)serial; (void)mime_type;
}

static void source_send(struct weston_data_source *base, const char *mime_type, int32_t fd)
{
    struct agent_source *source = (struct agent_source *)base;
    size_t left = strlen(source->text);
    const char *at = source->text;
    (void)mime_type;
    while (left > 0) {
        ssize_t n = write(fd, at, left);
        if (n <= 0)
            break;
        at += n;
        left -= (size_t)n;
    }
    close(fd);
}

static void source_free(void *data)
{
    struct agent_source *source = data;
    char **mime;
    wl_signal_emit(&source->base.destroy_signal, &source->base);  /* offers made from it let go */
    wl_array_for_each(mime, &source->base.mime_types) free(*mime);
    wl_array_release(&source->base.mime_types);
    free(source->text);
    free(source);
}

/* Weston calls this when another selection replaces ours, and detaches the seat from it right
 * after; the source is destroyed once that is done. */
static void source_cancel(struct weston_data_source *base)
{
    struct agent_source *source = (struct agent_source *)base;
    wl_event_loop_add_idle(wl_display_get_event_loop(source->display), source_free, source);
}

static int copy_text(struct agent_input *input, const char *text)
{
    static const char *types[] = {"text/plain;charset=utf-8", "text/plain", "UTF8_STRING", "STRING", "TEXT"};
    struct weston_seat *seat = seat_of(input);
    struct agent_source *source = calloc(1, sizeof *source);
    if (!source || !(source->text = strdup(text))) {
        free(source);
        return -1;
    }
    source->display = input->compositor->wl_display;
    wl_signal_init(&source->base.destroy_signal);
    wl_array_init(&source->base.mime_types);
    for (size_t i = 0; i < sizeof types / sizeof *types; ++i) {
        char **slot = wl_array_add(&source->base.mime_types, sizeof *slot);
        if (slot)
            *slot = strdup(types[i]);
    }
    source->base.accept = source_accept;
    source->base.send = source_send;
    source->base.cancel = source_cancel;
    weston_seat_set_selection(seat, &source->base, wl_display_next_serial(input->compositor->wl_display));
    return 0;
}

static char paste_text[3072];

/* The clipboard's text. The app that owns it writes into a pipe once Weston forwards the request,
 * so the clients are flushed first and the pipe read for up to 2 s. */
static const char *paste(struct agent_input *input)
{
    struct weston_seat *seat = seat_of(input);
    struct weston_data_source *source = seat->selection_data_source;
    const char *mime = NULL, **each;
    char raw[2048];
    size_t used = 0, out = 3;
    int fds[2];
    if (!source)
        return "ok ";
    wl_array_for_each(each, &source->mime_types) {
        if (!strcmp(*each, "text/plain;charset=utf-8")) { mime = *each; break; }
        if (!mime && (!strcmp(*each, "text/plain") || !strcmp(*each, "UTF8_STRING"))) mime = *each;
    }
    if (!mime)
        return "error: the clipboard holds no text";
    if (pipe2(fds, O_CLOEXEC) != 0)
        return "error: no pipe";
    source->send(source, mime, fds[1]);  /* closes the write end */
    wl_display_flush_clients(input->compositor->wl_display);
    for (int waited = 0; used < sizeof raw - 1 && waited < 2000;) {
        struct pollfd poller = {fds[0], POLLIN, 0};
        ssize_t n;
        if (poll(&poller, 1, 50) <= 0) {
            waited += 50;
            wl_display_flush_clients(input->compositor->wl_display);
            continue;
        }
        n = read(fds[0], raw + used, sizeof raw - 1 - used);
        if (n <= 0)
            break;
        used += (size_t)n;
    }
    close(fds[0]);
    raw[used] = 0;
    memcpy(paste_text, "ok ", 3);
    for (size_t i = 0; i < used && out < sizeof paste_text - 3; ++i) {
        if (raw[i] == '\n') { paste_text[out++] = '\\'; paste_text[out++] = 'n'; }
        else if (raw[i] == '\\') { paste_text[out++] = '\\'; paste_text[out++] = '\\'; }
        else if (raw[i] != '\r') paste_text[out++] = raw[i];
    }
    paste_text[out] = 0;
    return paste_text;
}

static char info_text[256];

static const char *info(struct agent_input *input)
{
    struct weston_seat *seat = seat_of(input), *each;
    struct weston_pointer *pointer = weston_seat_get_pointer(seat);
    struct weston_keyboard *keyboard = weston_seat_get_keyboard(seat);
    int seats = 0;
    wl_list_for_each(each, &input->compositor->seat_list, link) seats++;
    struct weston_output *output = first_output(input);
    snprintf(info_text, sizeof info_text,
             "ok seats=%d seat=%s pointer=%s%.0f,%.0f focus=%s keyboard-focus=%s repaint=%d frames=%u",
             seats, seat->seat_name ? seat->seat_name : "?", pointer ? "" : "none@",
             pointer ? pointer->pos.c.x : 0.0, pointer ? pointer->pos.c.y : 0.0,
             pointer && pointer->focus ? "window" : "none", keyboard && keyboard->focus ? "window" : "none",
             output ? (int)output->repaint_status : -1, input->frames);
    return info_text;
}


/* Writes the desktop's picture to input->frame_path (see the top of this file). */
static int write_picture(struct agent_input *input)
{
    struct weston_output *output = input->picture_output;
    struct weston_compositor *ec = input->compositor;
    char tmp[4200];
    uint32_t header[8];
    int fd, ok;
    if (!input->frame_path[0] || !output || !output->current_mode || !ec->renderer)
        return -1;
    int32_t w = output->current_mode->width, h = output->current_mode->height;
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192)
        return -1;
    size_t size = (size_t)w * (size_t)h * 4;
    if (size > input->pixels_size) {
        uint32_t *grown = realloc(input->pixels, size);
        if (!grown)
            return -1;
        input->pixels = grown;
        input->pixels_size = size;
    }
    read_pixels_func read_pixels = *(read_pixels_func *)ec->renderer;
    const struct pixel_format_info *format = pixel_format_get_info(AGENT_FORMAT_XRGB8888);
    if (!format || read_pixels(output, format, input->pixels, 0, 0, (uint32_t)w, (uint32_t)h) != 0)
        return -1;
    if (ec->capabilities & WESTON_CAP_CAPTURE_YFLIP) {
        uint32_t row[8192];
        for (int32_t y = 0; y < h / 2; ++y) {
            uint32_t *a = input->pixels + (size_t)y * w, *b = input->pixels + (size_t)(h - 1 - y) * w;
            memcpy(row, a, (size_t)w * 4); memcpy(a, b, (size_t)w * 4); memcpy(b, row, (size_t)w * 4);
        }
    }
    snprintf(tmp, sizeof tmp, "%s.tmp", input->frame_path);
    fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0)
        return -1;
    input->picture_seq++;
    memcpy(header, "NXAF", 4);
    header[1] = 1; header[2] = (uint32_t)w; header[3] = (uint32_t)h; header[4] = (uint32_t)w * 4;
    header[5] = 0; memcpy(&header[6], &input->picture_seq, 8);
    ok = write(fd, header, sizeof header) == (ssize_t)sizeof header && write(fd, input->pixels, size) == (ssize_t)size;
    close(fd);
    if (!ok || rename(tmp, input->frame_path) != 0) {
        unlink(tmp);
        return -1;
    }
    clock_gettime(CLOCK_MONOTONIC, &input->picture_last);
    input->picture_pending = 0;
    return 0;
}

static long since_ms(const struct timespec *then)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - then->tv_sec) * 1000 + (t.tv_nsec - then->tv_nsec) / 1000000;
}

static int picture_due(void *data)
{
    struct agent_input *input = data;
    if (input->picture_pending)
        write_picture(input);
    return 0;
}

static void repainted(struct wl_listener *listener, void *data)
{
    struct agent_input *input = wl_container_of(listener, input, picture);
    long waited = since_ms(&input->picture_last);
    (void)data;
    if (waited >= input->picture_interval_ms) {
        write_picture(input);
    } else if (!input->picture_pending) {
        /* Too soon after the last one: the newest repaint is written when the interval is up. */
        input->picture_pending = 1;
        wl_event_source_timer_update(input->picture_timer, (int)(input->picture_interval_ms - waited));
    }
}

static void output_created(struct wl_listener *listener, void *data)
{
    struct agent_input *input = wl_container_of(listener, input, picture);
    struct weston_output *output = data;
    if (input->picture_output)
        return;
    input->picture_output = output;
    wl_list_remove(&input->picture.link);
    input->picture.notify = repainted;
    wl_signal_add(&output->frame_signal, &input->picture);
}

/* Starts ARGV (fields split by \x1f) as a child of this compositor, so inside the same sandbox. */
static const char *spawn(char *fields)
{
    char *argv[64];
    int argc = 0;
    char *saveptr = NULL, *field;
    for (field = strtok_r(fields, "\x1f", &saveptr); field && argc < 63; field = strtok_r(NULL, "\x1f", &saveptr))
        if (*field)
            argv[argc++] = field;
    argv[argc] = NULL;
    if (argc == 0)
        return "error: run needs a program";
    pid_t pid = fork();
    if (pid < 0)
        return "error: cannot start it";
    if (pid == 0) {
        sigset_t all;
        char log[4200];
        const char *home = getenv("HOME");
        sigemptyset(&all);
        sigprocmask(SIG_SETMASK, &all, NULL);
        setsid();
        int null = open("/dev/null", O_RDONLY);
        if (null >= 0) { dup2(null, 0); close(null); }
        snprintf(log, sizeof log, "%s/.cache/agent-apps.log", home ? home : "/tmp");
        int out = open(log, O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW, 0600);
        if (out >= 0) { dup2(out, 1); dup2(out, 2); close(out); }
        for (int fd = 3; fd < 1024; ++fd)
            close(fd);
        unsetenv("NEXILOOP_AGENT_INPUT");
        unsetenv("NEXILOOP_AGENT_FRAME");
        if (home && chdir(home) != 0) { /* stays where it is */ }
        execvp(argv[0], argv);
        _exit(127);
    }
    static char answer[64];
    snprintf(answer, sizeof answer, "ok %d", (int)pid);
    return answer;
}

static const char *run(struct agent_input *input, char *line)
{
    if (!strncmp(line, "run\x1f", 4))
        return spawn(line + 4);
    if (!strcmp(line, "frame"))
        return write_picture(input) == 0 ? "ok" : "error: no picture yet";
    char *rest = NULL;
    char *verb = strtok_r(line, " ", &rest);
    if (!verb)
        return "error: empty command";
    if (!strcmp(verb, "move") || !strcmp(verb, "click")) {
        char *xs = strtok_r(NULL, " ", &rest), *ys = strtok_r(NULL, " ", &rest);
        if (!xs || !ys)
            return "error: needs X Y";
        move_to(input, atof(xs), atof(ys));
        if (!strcmp(verb, "click")) {
            int button = button_code(strtok_r(NULL, " ", &rest));
            if (button < 0)
                return "error: button is left, right or middle";
            press(input, button, 1);
            press(input, button, 0);
        }
        return "ok";
    }
    if (!strcmp(verb, "button")) {
        int button = button_code(strtok_r(NULL, " ", &rest));
        char *state = strtok_r(NULL, " ", &rest);
        if (button < 0 || !state)
            return "error: button left|right|middle down|up";
        press(input, button, !strcmp(state, "down"));
        return "ok";
    }
    if (!strcmp(verb, "keys")) {
        /* a chord in one go: down in order, up in reverse (no key held long enough to repeat) */
        long codes[8];
        int n = 0;
        char *code;
        while (n < 8 && (code = strtok_r(NULL, " ", &rest)))
            codes[n++] = strtol(code, NULL, 10);
        if (n == 0)
            return "error: keys CODE [CODE...]";
        for (int i = 0; i < n; ++i)
            if (codes[i] <= 0 || codes[i] > KEY_MAX)
                return "error: keys takes Linux key codes";
        for (int i = 0; i < n; ++i)
            key(input, (uint32_t)codes[i], 1);
        for (int i = n - 1; i >= 0; --i)
            key(input, (uint32_t)codes[i], 0);
        return "ok";
    }
    if (!strcmp(verb, "key") || !strcmp(verb, "tap")) {
        char *code = strtok_r(NULL, " ", &rest);
        char *state = strtok_r(NULL, " ", &rest);
        long value = code ? strtol(code, NULL, 10) : 0;
        if (value <= 0 || value > KEY_MAX)
            return "error: key CODE down|up (a Linux key code)";
        if (!strcmp(verb, "tap")) {
            key(input, (uint32_t)value, 1);
            key(input, (uint32_t)value, 0);
        } else {
            if (!state)
                return "error: key CODE down|up";
            key(input, (uint32_t)value, !strcmp(state, "down"));
        }
        return "ok";
    }
    if (!strcmp(verb, "type")) {
        const char *text = rest ? rest : "";
        while (*text) {
            int shift, code = *text > 0 ? ascii_key(*text, &shift) : -1;
            int32_t cp;
            if (code >= 0) {
                ++text;
                if (shift)
                    key(input, KEY_LEFTSHIFT, 1);
                key(input, (uint32_t)code, 1);
                key(input, (uint32_t)code, 0);
                if (shift)
                    key(input, KEY_LEFTSHIFT, 0);
                continue;
            }
            cp = next_codepoint(&text);
            if (cp < 0)
                return "error: type takes UTF-8 text";
            if (type_unicode(input, (uint32_t)cp) != 0)
                return "error: a character has no keysym";
        }
        return "ok";
    }
    if (!strcmp(verb, "scroll")) {
        char *xs = strtok_r(NULL, " ", &rest), *ys = strtok_r(NULL, " ", &rest);
        char *dys = strtok_r(NULL, " ", &rest), *dxs = strtok_r(NULL, " ", &rest);
        if (!xs || !ys || !dys)
            return "error: scroll X Y DY [DX]";
        move_to(input, atof(xs), atof(ys));
        scroll(input, atof(dys), dxs ? atof(dxs) : 0);
        return "ok";
    }
    if (!strcmp(verb, "copy")) {
        char *text = rest ? rest : "";
        unescape(text);
        return copy_text(input, text) == 0 ? "ok" : "error: out of memory";
    }
    if (!strcmp(verb, "paste"))
        return paste(input);
    if (!strcmp(verb, "info"))
        return info(input);
    return "error: unknown command (move, click, button, key, keys, tap, type, scroll, copy, paste, info, frame, run)";
}

static void close_client(struct client *client)
{
    wl_event_source_remove(client->source);
    wl_event_source_remove(client->timer);
    close(client->fd);
    free(client);
}

enum { SETTLE_POLL_MS = 15, SETTLE_LIMIT_MS = 2000 };

static int repainting(struct agent_input *input)
{
    struct weston_output *output = first_output(input);
    return output && output->repaint_status != REPAINT_NOT_SCHEDULED;
}

static long elapsed_ms(const struct timespec *since)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - since->tv_sec) * 1000 + (now.tv_nsec - since->tv_nsec) / 1000000;
}

/* Runs the complete lines received; returns -1 when the client was closed. */
static int process(struct client *client)
{
    char *newline;
    while ((newline = strchr(client->buffer, '\n'))) {
        const char *answer;
        size_t taken = (size_t)(newline - client->buffer) + 1;
        if (repainting(client->input)) {
            if (!client->waiting) {
                client->waiting = 1;
                clock_gettime(CLOCK_MONOTONIC, &client->waiting_since);
            }
            if (elapsed_ms(&client->waiting_since) < SETTLE_LIMIT_MS) {
                wl_event_source_timer_update(client->timer, SETTLE_POLL_MS);
                return 0;
            }
        }
        client->waiting = 0;
        *newline = 0;
        answer = run(client->input, client->buffer);
        if (write(client->fd, answer, strlen(answer)) < 0 || write(client->fd, "\n", 1) < 0) {
            close_client(client);
            return -1;
        }
        memmove(client->buffer, client->buffer + taken, client->used - taken + 1);
        client->used -= taken;
    }
    return 0;
}

static int settle_timer(void *data)
{
    process(data);
    return 0;
}

static int client_readable(int fd, uint32_t mask, void *data)
{
    struct client *client = data;
    ssize_t n;
    (void)fd;
    if (mask & (WL_EVENT_HANGUP | WL_EVENT_ERROR)) {
        close_client(client);
        return 0;
    }
    n = read(client->fd, client->buffer + client->used, sizeof client->buffer - 1 - client->used);
    if (n <= 0) {
        if (n < 0 && errno == EAGAIN)
            return 0;
        close_client(client);
        return 0;
    }
    client->used += (size_t)n;
    client->buffer[client->used] = 0;
    if (process(client) < 0)
        return 0;
    if (client->used >= sizeof client->buffer - 1)
        close_client(client);  /* a line too long to be a command */
    return 0;
}

static int listen_readable(int fd, uint32_t mask, void *data)
{
    struct agent_input *input = data;
    struct client *client;
    struct ucred cred;
    socklen_t length = sizeof cred;
    int peer = accept4(fd, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK);
    (void)mask;
    if (peer < 0)
        return 0;
    /* The socket is 0600 already; the peer is checked as well. */
    if (getsockopt(peer, SOL_SOCKET, SO_PEERCRED, &cred, &length) != 0 || cred.uid != getuid()) {
        close(peer);
        return 0;
    }
    client = calloc(1, sizeof *client);
    if (!client) {
        close(peer);
        return 0;
    }
    client->input = input;
    client->fd = peer;
    client->source = wl_event_loop_add_fd(wl_display_get_event_loop(input->compositor->wl_display), peer,
                                          WL_EVENT_READABLE, client_readable, client);
    client->timer = wl_event_loop_add_timer(wl_display_get_event_loop(input->compositor->wl_display),
                                            settle_timer, client);
    return 0;
}

static void destroyed(struct wl_listener *listener, void *data)
{
    struct agent_input *input = wl_container_of(listener, input, destroy);
    (void)data;
    wl_list_remove(&input->destroy.link);
    if (input->listen_source)
        wl_event_source_remove(input->listen_source);
    close(input->listen_fd);
    unlink(input->path);
    if (input->picture_timer)
        wl_event_source_remove(input->picture_timer);
    wl_list_remove(&input->picture.link);
    free(input->pixels);
    free(input);
}

WL_EXPORT int wet_module_init(struct weston_compositor *compositor, int *argc, char *argv[])
{
    struct agent_input *input;
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    const char *path = getenv("NEXILOOP_AGENT_INPUT");
    mode_t old;
    (void)argc;
    (void)argv;
    if (!path || !*path || strlen(path) >= sizeof address.sun_path) {
        weston_log("agent-input: NEXILOOP_AGENT_INPUT names no socket; not listening\n");
        return 0;
    }
    input = calloc(1, sizeof *input);
    if (!input)
        return -1;
    input->compositor = compositor;
    snprintf(input->path, sizeof input->path, "%s", path);
    memcpy(address.sun_path, path, strlen(path));
    unlink(path);
    input->listen_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    old = umask(077);
    if (input->listen_fd < 0 || bind(input->listen_fd, (struct sockaddr *)&address, sizeof address) != 0
        || listen(input->listen_fd, 4) != 0) {
        umask(old);
        weston_log("agent-input: cannot listen on %s: %s\n", path, strerror(errno));
        if (input->listen_fd >= 0)
            close(input->listen_fd);
        free(input);
        return -1;
    }
    umask(old);
    input->listen_source = wl_event_loop_add_fd(wl_display_get_event_loop(compositor->wl_display), input->listen_fd,
                                                WL_EVENT_READABLE, listen_readable, input);
    input->destroy.notify = destroyed;
    wl_signal_add(&compositor->destroy_signal, &input->destroy);
    /* The picture for the viewer, of the first output (a headless Agent Desktop has one). */
    const char *frame = getenv("NEXILOOP_AGENT_FRAME");
    const char *fps = getenv("NEXILOOP_AGENT_FPS");
    long rate = fps ? strtol(fps, NULL, 10) : 8;
    input->picture_interval_ms = 1000 / (rate > 0 && rate <= 60 ? rate : 8);
    input->picture.notify = output_created;
    wl_list_init(&input->picture.link);
    if (frame && *frame && strlen(frame) < sizeof input->frame_path) {
        struct weston_output *output;
        snprintf(input->frame_path, sizeof input->frame_path, "%s", frame);
        input->picture_timer = wl_event_loop_add_timer(wl_display_get_event_loop(compositor->wl_display),
                                                       picture_due, input);
        wl_list_for_each(output, &compositor->output_list, link) {
            output_created(&input->picture, output);
            break;
        }
        if (!input->picture_output)
            wl_signal_add(&compositor->output_created_signal, &input->picture);
    }
    weston_log("agent-input: listening on %s\n", path);
    return 0;
}
