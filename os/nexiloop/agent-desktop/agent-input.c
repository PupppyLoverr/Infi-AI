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
 *   type TEXT              ASCII text on a US layout
 *   info                   the seat, pointer position and what has focus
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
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
int weston_seat_init_keyboard(struct weston_seat *seat, struct xkb_keymap *keymap);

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

static const char *run(struct agent_input *input, char *line)
{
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
        for (; *text; ++text) {
            int shift, code = ascii_key(*text, &shift);
            if (code < 0)
                return "error: type takes ASCII text";
            if (shift)
                key(input, KEY_LEFTSHIFT, 1);
            key(input, (uint32_t)code, 1);
            key(input, (uint32_t)code, 0);
            if (shift)
                key(input, KEY_LEFTSHIFT, 0);
        }
        return "ok";
    }
    if (!strcmp(verb, "info"))
        return info(input);
    return "error: unknown command (move, click, button, key, tap, type, info)";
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
    weston_log("agent-input: listening on %s\n", path);
    return 0;
}
