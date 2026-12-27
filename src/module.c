// GTK 3/X11 only. The gesture controller accepts touch, not mouse or stylus clicks.
#include "hints.h"
#include "widgets.h"
#include <gdk/gdkx.h>
#include <math.h>

#define TOUCH_KEY "pad.touch"
#define BLUR_KEY "pad.touch.blur"

typedef struct {
    PtSurface surface;
    PtPan pan;
    GtkGesture *gesture;
    GtkScrolledWindow *paused;
    guint tick, hold, reveal, show;
} Touch;

static bool active(GtkWidget *widget) {
    GtkWidget *top = gtk_widget_get_toplevel(widget);
    return gtk_widget_is_drawable(widget) && GTK_IS_WINDOW(top) &&
           gtk_window_is_active(GTK_WINDOW(top));
}

// Focus-out precedes the assignment of the next focus widget. Collapse a
// burst into a single check of the final destination in this window.
static gboolean after_blur(gpointer data) {
    GtkWidget *top = data;
    g_object_set_data(G_OBJECT(top), BLUR_KEY, NULL);
    if (!active(top))
        return G_SOURCE_REMOVE;
    GtkWidget *next = gtk_window_get_focus(GTK_WINDOW(top));
    GdkWindow *win = gtk_widget_get_window(top);
    if (next && !pt_writable(next) && win && GDK_IS_X11_WINDOW(win))
        pt_hint_blur((uint32_t)gdk_x11_window_get_xid(win));
    return G_SOURCE_REMOVE;
}

static void queue_blur(GtkWidget *widget) {
    GtkWidget *top = gtk_widget_get_toplevel(widget);
    if (!GTK_IS_WINDOW(top) || !gtk_window_is_active(GTK_WINDOW(top)))
        return;
    if (g_object_get_data(G_OBJECT(top), BLUR_KEY))
        return;
    g_object_set_data(G_OBJECT(top), BLUR_KEY, GINT_TO_POINTER(1));
    g_timeout_add_full(G_PRIORITY_DEFAULT, 45, after_blur, g_object_ref(top), g_object_unref);
}

static gboolean request_keyboard(gpointer data) {
    Touch *t = data;
    t->show = 0;
    GtkWidget *w = t->surface.widget;
    if (active(w) && gtk_widget_is_focus(w) && pt_writable(w))
        pt_hint_show();
    return G_SOURCE_REMOVE;
}

static void clear_callbacks(Touch *t) {
    g_clear_handle_id(&t->show, g_source_remove);
    g_clear_handle_id(&t->hold, g_source_remove);
    g_clear_handle_id(&t->reveal, g_source_remove);
    if (t->tick) {
        gtk_widget_remove_tick_callback(t->surface.widget, t->tick);
        t->tick = 0;
    }
}

static void stop(Touch *t) {
    t->pan.phase = PT_IDLE;
    clear_callbacks(t);
    pt_viewport_end(&t->surface.viewport);
}

static gboolean focus_lost(GtkWidget *w, GdkEventFocus *event, Touch *t) {
    (void)event;
    stop(t);
    if (pt_hints_enabled())
        queue_blur(w);
    return FALSE;
}

static gboolean key_pressed(GtkWidget *w, GdkEventKey *event, Touch *t) {
    (void)w;
    (void)event;
    stop(t);
    return FALSE;
}

static gboolean glide(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    Touch *t = data;
    double pixels;
    if (active(w) && pt_step(&t->pan, gdk_frame_clock_get_frame_time(clock), &pixels) &&
        pt_scroll(&t->surface, t->pan.axis, pixels))
        return G_SOURCE_CONTINUE;
    t->pan.phase = PT_IDLE;
    if (active(w) && pt_align(&t->surface, gdk_frame_clock_get_frame_time(clock)))
        return G_SOURCE_CONTINUE;
    pt_viewport_end(&t->surface.viewport);
    t->tick = 0;
    return G_SOURCE_REMOVE;
}

static gboolean select_word(gpointer data) {
    Touch *t = data;
    t->hold = 0;
    if (t->pan.phase == PT_PRESS && active(t->surface.widget) && pt_select_word(&t->surface))
        t->pan.phase = PT_SELECT;
    return G_SOURCE_REMOVE;
}

static guint32 event_ms(GtkGesture *gesture) {
    GdkEventSequence *sequence = gtk_gesture_get_last_updated_sequence(gesture);
    const GdkEvent *event = gtk_gesture_get_last_event(gesture, sequence);
    return event ? gdk_event_get_time(event) : GDK_CURRENT_TIME;
}

static void begin(GtkGestureDrag *drag, double x, double y, Touch *t) {
    GtkGesture *gesture = GTK_GESTURE(drag);
    clear_callbacks(t);
    pt_press(&t->pan, g_get_monotonic_time(), event_ms(gesture));
    t->surface.braked = t->pan.phase == PT_BRAKE;
    if (!t->surface.braked && t->surface.viewport) {
        // A touch can land on a partially visible line during the final snap.
        y += pt_viewport_offset(t->surface.viewport);
        pt_viewport_end(&t->surface.viewport);
    }
    t->surface.x = x;
    t->surface.y = y;
    if (t->surface.kind == PT_NATIVE)
        return;
    if (t->surface.kind == PT_EDITOR && t->pan.phase == PT_PRESS) {
        if (pt_in_margin(t->surface.widget, x)) {
            stop(t);
            gtk_gesture_set_state(gesture, GTK_EVENT_SEQUENCE_DENIED);
            return;
        }
        t->hold = g_timeout_add(PT_HOLD_MS, select_word, t);
    }
    gtk_gesture_set_state(gesture, GTK_EVENT_SEQUENCE_CLAIMED);
}

static void update(GtkGestureDrag *drag, double x, double y, Touch *t) {
    if (t->pan.phase == PT_SELECT) {
        if (active(t->surface.widget))
            pt_extend_selection(&t->surface, x, y);
        return;
    }
    if (t->pan.phase == PT_IDLE)
        return;
    const gint64 now = g_get_monotonic_time();
    if (t->pan.phase != PT_DRAG) {
        if (!pt_past_slop(x, y) &&
            (t->surface.kind == PT_NATIVE || !pt_vertical_intent(x, y, now - t->pan.down_us)))
            return;
        g_clear_handle_id(&t->hold, g_source_remove);
        if (!pt_start_drag(&t->pan, now, x, y) || !pt_prepare(&t->surface, t->pan.axis)) {
            stop(t);
            if (t->surface.kind != PT_NATIVE)
                gtk_gesture_set_state(GTK_GESTURE(drag), GTK_EVENT_SEQUENCE_DENIED);
            return;
        }
    }
    const double pixels = pt_move(&t->pan, now, event_ms(GTK_GESTURE(drag)), x, y);
    pt_scroll(&t->surface, t->pan.axis, pixels);
}

static gboolean reveal(gpointer data) {
    Touch *t = data;
    t->reveal = 0;
    GtkWidget *w = t->surface.widget;
    if (active(w) && gtk_widget_has_focus(w))
        pt_reveal_caret(w);
    return G_SOURCE_REMOVE;
}

static void tap(Touch *t) {
    if (t->surface.kind == PT_EDITOR) {
        if (!pt_place_caret(&t->surface))
            return;
        t->reveal = g_timeout_add(460, reveal, t);
    } else if (t->surface.kind == PT_TERMINAL) {
        gtk_gesture_set_state(t->gesture, GTK_EVENT_SEQUENCE_DENIED);
        gtk_widget_grab_focus(t->surface.widget);
    }
    if (pt_hints_enabled())
        t->show = g_idle_add(request_keyboard, t);
}

static void end(GtkGestureDrag *drag, double x, double y, Touch *t) {
    (void)drag;
    clear_callbacks(t);
    switch (pt_release(&t->pan, g_get_monotonic_time(), x, y)) {
    case PT_TAP:
        tap(t);
        break;
    case PT_FLING:
        t->tick = gtk_widget_add_tick_callback(t->surface.widget, glide, t, NULL);
        break;
    case PT_NO_ACTION:
        if (t->surface.viewport)
            t->tick = gtk_widget_add_tick_callback(t->surface.widget, glide, t, NULL);
        break;
    }
}

static void cancel(GtkGesture *gesture, GdkEventSequence *sequence, Touch *t) {
    (void)gesture;
    (void)sequence;
    stop(t);
}

// Disable a competing kinetic handler only on the direct scroll container
// while our own scrollable child is mapped. Never alter a surrounding page.
static void pause_parent(Touch *t) {
    GtkWidget *w = t->surface.widget;
    if (t->surface.kind == PT_NATIVE || t->paused || !GTK_IS_SCROLLABLE(w))
        return;
    GtkWidget *parent = gtk_widget_get_parent(w);
    if (!GTK_IS_SCROLLED_WINDOW(parent))
        return;
    GtkScrolledWindow *scrolled = GTK_SCROLLED_WINDOW(parent);
    if (!gtk_scrolled_window_get_kinetic_scrolling(scrolled))
        return;
    t->paused = scrolled;
    g_object_add_weak_pointer(G_OBJECT(scrolled), (gpointer *)&t->paused);
    gtk_scrolled_window_set_kinetic_scrolling(scrolled, FALSE);
}

static void resume_parent(Touch *t) {
    if (!t->paused)
        return;
    GtkScrolledWindow *parent = t->paused;
    g_object_remove_weak_pointer(G_OBJECT(parent), (gpointer *)&t->paused);
    t->paused = NULL;
    gtk_scrolled_window_set_kinetic_scrolling(parent, TRUE);
}

static void unmap(GtkWidget *w, Touch *t) {
    (void)w;
    stop(t);
    // Unmapping can swallow the matching touch end. Release the controller's
    // sequence as well, so the next drag does not fall through as a click.
    gtk_event_controller_reset(GTK_EVENT_CONTROLLER(t->gesture));
    resume_parent(t);
}

static void drop(gpointer data) {
    Touch *t = data;
    stop(t);
    resume_parent(t);
    g_signal_handlers_disconnect_by_data(t->gesture, t);
    g_object_unref(t->gesture);
    g_free(t);
}

static void remap(GtkWidget *w, Touch *t) {
    (void)w;
    pause_parent(t);
}

static void attach(GtkWidget *w, PtKind kind) {
    Touch *t = g_new0(Touch, 1);
    t->surface = (PtSurface){.widget = w, .kind = kind};
    GtkGesture *g = t->gesture = gtk_gesture_drag_new(w);
    gtk_gesture_single_set_touch_only(GTK_GESTURE_SINGLE(g), TRUE);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(g), GTK_PHASE_CAPTURE);
    g_signal_connect(g, "drag-begin", G_CALLBACK(begin), t);
    g_signal_connect(g, "drag-update", G_CALLBACK(update), t);
    g_signal_connect(g, "drag-end", G_CALLBACK(end), t);
    g_signal_connect(g, "cancel", G_CALLBACK(cancel), t);
    g_signal_connect(w, "map", G_CALLBACK(remap), t);
    g_signal_connect(w, "unmap", G_CALLBACK(unmap), t);
    g_signal_connect(w, "focus-out-event", G_CALLBACK(focus_lost), t);
    g_signal_connect(w, "key-press-event", G_CALLBACK(key_pressed), t);
    g_object_set_data_full(G_OBJECT(w), TOUCH_KEY, t, drop);
    pause_parent(t);
}

static gboolean mapped(GSignalInvocationHint *hint, guint n, const GValue *values, gpointer data) {
    (void)hint;
    (void)n;
    (void)data;
    GtkWidget *w = g_value_get_object(values);
    // A previous module version may own this key. Never interpret its data.
    if (g_object_get_data(G_OBJECT(w), TOUCH_KEY))
        return TRUE;
    const PtKind kind = pt_kind(w);
    if (kind == PT_OTHER || (kind == PT_NATIVE && !pt_hints_enabled()))
        return TRUE;
    if (GDK_IS_X11_DISPLAY(gtk_widget_get_display(w)))
        attach(w, kind);
    return TRUE;
}

G_MODULE_EXPORT void gtk_module_init(gint *argc, gchar ***argv) {
    (void)argc;
    (void)argv;
    static gboolean ready = FALSE;
    if (ready)
        return;
    ready = TRUE;
    gpointer klass = g_type_class_ref(GTK_TYPE_WIDGET);
    g_signal_add_emission_hook(g_signal_lookup("map", GTK_TYPE_WIDGET), 0, mapped, NULL, NULL);
    g_type_class_unref(klass);
}
