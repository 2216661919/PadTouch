#pragma once
// Input goes only through this GTK process. Never inject at the desktop level.
#include "check.h"
#include "probe.h"
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <stdint.h>

static Probe sink;

static void cleanup(void) {
    probe_close(&sink);
}

static GdkDevice *pointer, *source;
static GtkWidget *window;
static char blur[16];

static void pump(unsigned ms) {
    const gint64 deadline = g_get_monotonic_time() + (gint64)ms * 1000;
    while (g_get_monotonic_time() < deadline) {
        if (!g_main_context_iteration(NULL, FALSE))
            g_usleep(1000);
    }
}

static void start(void) {
    CHECK(probe_open(&sink));
    CHECK(atexit(cleanup) == 0);
    CHECK(gtk_init_check(NULL, NULL));
    CHECK(GDK_IS_X11_DISPLAY(gdk_display_get_default()));
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "PadTouch tests");
    gtk_window_set_default_size(GTK_WINDOW(window), 660, 496);
    GdkSeat *seat = gdk_display_get_default_seat(gdk_display_get_default());
    pointer = gdk_seat_get_pointer(seat);
    GList *devices = gdk_seat_get_slaves(seat, GDK_SEAT_CAPABILITY_TOUCH);
    source = devices ? devices->data : pointer;
    g_list_free(devices);
    CHECK(pointer && source);
}

static void show(void) {
    gtk_widget_show_all(window);
    gtk_window_present(GTK_WINDOW(window));
    GdkWindow *native = gtk_widget_get_window(window);
    g_snprintf(blur, sizeof(blur), "blur%lu", (unsigned long)gdk_x11_window_get_xid(native));
    for (int i = 0; i < 100 && !gtk_window_is_active(GTK_WINDOW(window)); ++i)
        pump(10);
    CHECK(gtk_window_is_active(GTK_WINDOW(window)));
    pump(80);
}

static void expect(const char *message) {
    char data[32];
    pump(80);
    if (message) {
        ssize_t n = recv(sink.fd, data, sizeof(data), MSG_DONTWAIT);
        if (n < 0)
            fprintf(stderr, "Expected one '%s' hint, received none\n", message);
        CHECK(n == (ssize_t)strlen(message) && memcmp(data, message, (size_t)n) == 0);
    }
    CHECK(recv(sink.fd, data, sizeof(data), MSG_DONTWAIT) < 0 &&
          (errno == EAGAIN || errno == EWOULDBLOCK));
}

// Widgets that share a drawing surface (e.g. VTE) receive input in a
// dedicated child window. Do not send their events to the scroll container.
static GdkWindow *event_window(GtkWidget *widget) {
    if (GTK_IS_TEXT_VIEW(widget))
        return gtk_text_view_get_window(GTK_TEXT_VIEW(widget), GTK_TEXT_WINDOW_TEXT);
    GdkWindow *native = gtk_widget_get_window(widget);
    if (gtk_widget_get_has_window(widget))
        return native;
    GList *children = gdk_window_get_children(native);
    GdkWindow *result = NULL;
    for (GList *child = children; child; child = child->next) {
        gpointer owner = NULL;
        gdk_window_get_user_data(child->data, &owner);
        if (owner == widget) {
            result = child->data;
            break;
        }
    }
    g_list_free(children);
    if (!result) {
        fputs("No input surface for the test widget\n", stderr);
        exit(1);
    }
    return result;
}

static void touch(GtkWidget *w, GdkEventType type, int x, int y) {
    static uintptr_t sequence = 1;
    if (type == GDK_TOUCH_BEGIN)
        sequence++;
    GdkWindow *native = event_window(w);
    GdkEvent *e = gdk_event_new(type);
    int a, b;
    gdk_window_get_origin(native, &a, &b);
    e->touch.window = g_object_ref(native);
    e->touch.x = x;
    e->touch.y = y;
    e->touch.x_root = a + x;
    e->touch.y_root = b + y;
    e->touch.sequence = (GdkEventSequence *)sequence;
    e->touch.time = (guint32)(g_get_monotonic_time() / 1000);
    e->touch.emulating_pointer = TRUE;
    e->touch.state = type == GDK_TOUCH_BEGIN ? 0 : GDK_BUTTON1_MASK;
    gdk_event_set_device(e, pointer);
    gdk_event_set_source_device(e, source);
    gtk_main_do_event(e);
    gdk_event_free(e);
}

static void tap_at(GtkWidget *w, int x, int y) {
    touch(w, GDK_TOUCH_BEGIN, x, y);
    touch(w, GDK_TOUCH_END, x, y);
}

static void finish(void) {
    g_object_add_weak_pointer(G_OBJECT(window), (gpointer *)&window);
    gtk_widget_destroy(window);
    expect(NULL);
    CHECK(window == NULL);
    probe_close(&sink);
}
