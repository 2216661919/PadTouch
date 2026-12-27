#include "viewport.h"

// Scintilla exposes a whole-line position. Give its renderer one extra line
// during a gesture, leaving the visible window and the scrollbar geometry alone.
// Keep this adapter restricted to the known GTK 3 child layout.
struct PtViewport {
    GtkWidget *editor, *area, *vertical, *horizontal;
    int height, offset, children;
    guint draw_signal;
    gulong hook, allocation;
};

static void inspect(GtkWidget *child, gpointer data) {
    PtViewport *v = data;
    ++v->children;
    if (GTK_IS_DRAWING_AREA(child))
        v->area = child;
    else if (GTK_IS_SCROLLBAR(child)) {
        if (gtk_orientable_get_orientation(GTK_ORIENTABLE(child)) == GTK_ORIENTATION_VERTICAL)
            v->vertical = child;
        else
            v->horizontal = child;
    }
}

gboolean pt_viewport_room(PtViewport *v, int lines) {
    GtkAdjustment *a = gtk_range_get_adjustment(GTK_RANGE(v->vertical));
    // Give the last partial page to the editor so the final row stays reachable.
    return gtk_adjustment_get_value(a) + lines <
           gtk_adjustment_get_upper(a) - gtk_adjustment_get_page_size(a) - 1;
}

static void reserve(GtkWidget *editor, GtkAllocation *box, PtViewport *v) {
    if (!gtk_widget_get_mapped(editor))
        return;
    GtkAllocation outer = *box, taller = outer;
    GtkWidget *children[] = {v->area, v->horizontal, v->vertical};
    GtkAllocation saved[G_N_ELEMENTS(children)];
    for (guint i = 0; i < G_N_ELEMENTS(children); ++i)
        gtk_widget_get_allocation(children[i], &saved[i]);

    g_signal_handler_block(editor, v->allocation);
    taller.height += v->height;
    gtk_widget_size_allocate(editor, &taller);
    gtk_widget_set_allocation(editor, &outer);
    gdk_window_resize(gtk_widget_get_window(editor), outer.width, outer.height);
    for (guint i = 0; i < G_N_ELEMENTS(children); ++i)
        if (gtk_widget_get_visible(children[i]))
            gtk_widget_size_allocate(children[i], &saved[i]);
    g_signal_handler_unblock(editor, v->allocation);
}

// A normal draw callback is wrapped in cairo_save/restore separately from
// Scintilla's own draw handler. Translate before dispatch and only for this area.
static gboolean translate(GSignalInvocationHint *hint, guint count, const GValue *args,
                          gpointer data) {
    (void)hint;
    (void)count;
    PtViewport *v = data;
    if (v->offset && g_value_get_object(args) == v->area)
        cairo_translate(g_value_get_boxed(args + 1), 0, -v->offset);
    return TRUE;
}

PtViewport *pt_viewport_begin(GtkWidget *editor, int line_height) {
    if (!GTK_IS_CONTAINER(editor) || !gtk_widget_get_has_window(editor) ||
        !gtk_widget_get_mapped(editor) || line_height < 2 || line_height > 256)
        return NULL;
    PtViewport *v = g_new0(PtViewport, 1);
    v->editor = editor;
    v->height = line_height;
    gtk_container_forall(GTK_CONTAINER(editor), inspect, v);
    if (v->children != 3 || !v->area || !v->vertical || !v->horizontal || !pt_viewport_room(v, 1)) {
        g_free(v);
        return NULL;
    }
    v->draw_signal = g_signal_lookup("draw", GTK_TYPE_WIDGET);
    v->hook = g_signal_add_emission_hook(v->draw_signal, 0, translate, v, NULL);
    v->allocation = g_signal_connect_after(editor, "size-allocate", G_CALLBACK(reserve), v);
    GtkAllocation box;
    gtk_widget_get_allocation(editor, &box);
    reserve(editor, &box, v);
    return v;
}

int pt_viewport_offset(const PtViewport *v) {
    return v->offset;
}

void pt_viewport_paint(PtViewport *v, int offset) {
    if (v->offset == offset)
        return;
    v->offset = offset;
    gtk_widget_queue_draw(v->area);
}

void pt_viewport_end(PtViewport **slot) {
    PtViewport *v = *slot;
    if (!v)
        return;
    *slot = NULL;
    g_signal_remove_emission_hook(v->draw_signal, v->hook);
    GtkWidget *editor = v->editor;
    g_signal_handler_disconnect(editor, v->allocation);
    if (gtk_widget_get_mapped(editor)) {
        GtkAllocation box;
        gtk_widget_get_allocation(editor, &box);
        gtk_widget_queue_resize(editor);
        gtk_widget_size_allocate(editor, &box);
        gtk_widget_queue_draw(editor);
    }
    g_free(v);
}
