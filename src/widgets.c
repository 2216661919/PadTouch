#include "widgets.h"
#include <dlfcn.h>
#include <math.h>

// Scintilla's public message ABI. Resolve it in the host so an ordinary GTK
// application does not need to link against an editor or a terminal library.
// https://www.scintilla.org/ScintillaDoc.html
struct _ScintillaObject;
typedef intptr_t (*SendMessage)(struct _ScintillaObject *, unsigned, uintptr_t, intptr_t);
static SendMessage api;

static intptr_t send_message(GtkWidget *w, unsigned message, intptr_t first, intptr_t second) {
    return api((struct _ScintillaObject *)w, message, (uintptr_t)first, second);
}

enum {
    SCI_POSITIONFROMPOINT = 2022,
    SCI_POSITIONFROMPOINTCLOSE = 2023,
    SCI_GOTOPOS = 2025,
    SCI_GETLINEENDPOSITION = 2136,
    SCI_GETREADONLY = 2140,
    SCI_GETFIRSTVISIBLELINE = 2152,
    SCI_GETLINECOUNT = 2154,
    SCI_SETSEL = 2160,
    SCI_POINTXFROMPOSITION = 2164,
    SCI_LINESCROLL = 2168,
    SCI_SCROLLCARET = 2169,
    SCI_DOCLINEFROMVISIBLE = 2221,
    SCI_GETMARGINWIDTHN = 2243,
    SCI_GETMARGINS = 2253,
    SCI_WORDSTARTPOSITION = 2266,
    SCI_WORDENDPOSITION = 2267,
    SCI_GETWRAPMODE = 2269,
    SCI_TEXTHEIGHT = 2279,
    SCI_LINESONSCREEN = 2370,
    SCI_SETXOFFSET = 2397,
    SCI_GETXOFFSET = 2398
};

static bool instance(GtkWidget *w, const char *name) {
    const GType type = g_type_from_name(name);
    return type && g_type_is_a(G_OBJECT_TYPE(w), type);
}

PtKind pt_kind(GtkWidget *w) {
    if (GTK_IS_ENTRY(w) || GTK_IS_TEXT_VIEW(w))
        return PT_NATIVE;
    if (GTK_IS_SCROLLABLE(w) && instance(w, "VteTerminal"))
        return PT_TERMINAL;
    if (!instance(w, "ScintillaObject") && !instance(w, "Scintilla"))
        return PT_OTHER;
    if (!api)
        api = (SendMessage)dlsym(RTLD_DEFAULT, "scintilla_object_send_message");
    if (!api)
        api = (SendMessage)dlsym(RTLD_DEFAULT, "scintilla_send_message");
    return api ? PT_EDITOR : PT_OTHER;
}

bool pt_writable(GtkWidget *w) {
    if (!w || !gtk_widget_is_sensitive(w))
        return false;
    if (GTK_IS_EDITABLE(w))
        return gtk_editable_get_editable(GTK_EDITABLE(w));
    if (GTK_IS_TEXT_VIEW(w))
        return gtk_text_view_get_editable(GTK_TEXT_VIEW(w));
    const PtKind kind = pt_kind(w);
    if (kind == PT_TERMINAL) {
        // VTE can show output with user input explicitly disabled.
        gboolean enabled = TRUE;
        if (g_object_class_find_property(G_OBJECT_GET_CLASS(w), "input-enabled"))
            g_object_get(w, "input-enabled", &enabled, NULL);
        return enabled;
    }
    return kind == PT_EDITOR && !send_message(w, SCI_GETREADONLY, 0, 0);
}

bool pt_in_margin(GtkWidget *w, double x) {
    const intptr_t count = send_message(w, SCI_GETMARGINS, 0, 0);
    int margin = 0;
    for (int i = 0; i < CLAMP(count, 0, 16); i++)
        margin += (int)send_message(w, SCI_GETMARGINWIDTHN, i, 0);
    return x < margin;
}

// Bound horizontal panning to the visible document, not Scintilla's virtual
// blank width. Only layout queries are needed, never document text.
static int horizontal_limit(GtkWidget *w) {
    if (send_message(w, SCI_GETWRAPMODE, 0, 0))
        return 0;
    const int width = gtk_widget_get_allocated_width(w);
    const intptr_t offset = send_message(w, SCI_GETXOFFSET, 0, 0);
    const intptr_t first = send_message(w, SCI_GETFIRSTVISIBLELINE, 0, 0);
    const intptr_t visible = send_message(w, SCI_LINESONSCREEN, 0, 0) + 1;
    const intptr_t total = send_message(w, SCI_GETLINECOUNT, 0, 0);
    int limit = (int)CLAMP(offset, 0, 1000000);
    for (int i = 0; i < CLAMP(visible, 1, 96); ++i) {
        const intptr_t line = send_message(w, SCI_DOCLINEFROMVISIBLE, first + i, 0);
        if (line < 0 || line >= total)
            break;
        const intptr_t end = send_message(w, SCI_GETLINEENDPOSITION, line, 0);
        if (end < 0)
            break;
        const intptr_t x = send_message(w, SCI_POINTXFROMPOSITION, 0, end);
        const int64_t extent = (int64_t)x + offset - width + 28;
        limit = (int)CLAMP(extent, limit, 1000000);
    }
    return limit;
}

bool pt_prepare(PtSurface *s, PtAxis axis) {
    s->braked = false;
    if (s->viewport && axis == PT_VERTICAL)
        return true;
    pt_viewport_end(&s->viewport);
    s->remainder = 0;
    if (s->kind == PT_TERMINAL)
        return axis == PT_VERTICAL;
    if (s->kind != PT_EDITOR)
        return false;
    if (axis == PT_HORIZONTAL) {
        s->x_limit = horizontal_limit(s->widget);
        return s->x_limit > 0;
    }
    // Line height is fixed for this drag. Re-read it on the next gesture.
    const intptr_t height = send_message(s->widget, SCI_TEXTHEIGHT, 0, 0);
    s->line_height = (int)MAX(height, 1);
    s->align_start = 0;
    if (!g_getenv("PADTOUCH_ROWS"))
        s->viewport = pt_viewport_begin(s->widget, s->line_height);
    return true;
}

static bool move_terminal(GtkWidget *w, double pixels) {
    GtkAdjustment *a = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(w));
    if (!a)
        return false;
    const double page = gtk_adjustment_get_page_size(a);
    const double unit = page > 0 ? gtk_widget_get_allocated_height(w) / page : 20;
    const double old = gtk_adjustment_get_value(a);
    const double next = old + pixels / fmax(1, unit);
    const double bottom = gtk_adjustment_get_upper(a) - page;
    if ((pixels > 0 && old >= bottom - .01) ||
        (pixels < 0 && old <= gtk_adjustment_get_lower(a) + .01))
        return false;
    gtk_adjustment_set_value(a, next);
    return true;
}

static bool move_editor(PtSurface *s, PtAxis axis, int amount) {
    GtkWidget *w = s->widget;
    if (axis == PT_HORIZONTAL) {
        const intptr_t old = send_message(w, SCI_GETXOFFSET, 0, 0);
        const intptr_t next = CLAMP((int64_t)old + amount, 0, s->x_limit);
        if (next == old)
            return false;
        send_message(w, SCI_SETXOFFSET, next, 0);
        return send_message(w, SCI_GETXOFFSET, 0, 0) != old;
    }
    const intptr_t old = send_message(w, SCI_GETFIRSTVISIBLELINE, 0, 0);
    send_message(w, SCI_LINESCROLL, 0, amount);
    return send_message(w, SCI_GETFIRSTVISIBLELINE, 0, 0) != old;
}

static bool scroll_vertical(PtSurface *s) {
    int height = s->line_height;
    int lines = (int)CLAMP(floor(s->remainder / height), -1000000, 1000000);
    if (!pt_viewport_room(s->viewport, lines)) {
        pt_viewport_end(&s->viewport);
        lines = (int)CLAMP(round(s->remainder / height), -1000000, 1000000);
    }
    s->remainder -= lines * height;
    if (lines && !move_editor(s, PT_VERTICAL, lines)) {
        s->remainder = 0;
        if (s->viewport)
            pt_viewport_paint(s->viewport, 0);
        return false;
    }
    if (s->viewport)
        pt_viewport_paint(s->viewport, (int)round(s->remainder));
    return true;
}

// At rest the native view has no offset. The last few pixels settle over
// three or four frames. No coordinate conversion remains for a mouse click.
bool pt_align(PtSurface *s, gint64 now) {
    if (!s->viewport)
        return false;
    if (!s->align_start) {
        s->align_start = now;
        s->align_from = s->remainder;
    }
    const double goal = !s->braked && s->align_from > s->line_height / 2.0 ? s->line_height : 0;
    const double k = CLAMP((double)(now - s->align_start) / 60000.0, 0., 1.);
    const int at = (int)round(goal + (s->align_from - goal) * (1 - k) * (1 - k));
    if (at != (int)goal) {
        pt_viewport_paint(s->viewport, at);
        return true;
    }
    pt_viewport_end(&s->viewport);
    if (goal > 0)
        move_editor(s, PT_VERTICAL, 1);
    s->remainder = 0;
    return false;
}

bool pt_scroll(PtSurface *s, PtAxis axis, double pixels) {
    if (!gtk_widget_get_mapped(s->widget) || !isfinite(pixels))
        return false;
    if (fabs(pixels) < .0001)
        return true;
    if (s->kind == PT_TERMINAL)
        return move_terminal(s->widget, pixels);
    // Preserve fractional movement across drag events and animation frames.
    const int unit = axis == PT_HORIZONTAL ? 1 : s->line_height;
    s->remainder += pixels;
    if (axis == PT_VERTICAL && s->viewport)
        return scroll_vertical(s);
    const double shift = round(s->remainder / unit);
    if (shift == 0)
        return true;
    s->remainder -= shift * unit;
    return move_editor(s, axis, (int)CLAMP(shift, -1000000, 1000000));
}

static intptr_t position(PtSurface *s, unsigned action, double dx, double dy) {
    const double x = s->x + dx, y = s->y + dy;
    if (!isfinite(x) || !isfinite(y))
        return -1;
    return send_message(s->widget, action, (intptr_t)CLAMP(x, 0, G_MAXINT),
                        (intptr_t)CLAMP(y, 0, G_MAXINT));
}

bool pt_select_word(PtSurface *s) {
    GtkWidget *w = s->widget;
    const intptr_t pos = position(s, SCI_POSITIONFROMPOINTCLOSE, 0, 0);
    if (pos < 0)
        return false;
    s->anchor = send_message(w, SCI_WORDSTARTPOSITION, pos, 1);
    s->word_end = send_message(w, SCI_WORDENDPOSITION, pos, 1);
    if (s->anchor < 0 || s->word_end <= s->anchor)
        return false;
    gtk_widget_grab_focus(w);
    send_message(w, SCI_SETSEL, s->anchor, s->word_end);
    return true;
}

void pt_extend_selection(PtSurface *s, double x, double y) {
    const intptr_t pos = position(s, SCI_POSITIONFROMPOINT, x, y);
    if (pos < 0)
        return;
    if (pos < s->anchor)
        send_message(s->widget, SCI_SETSEL, s->word_end, pos);
    else
        send_message(s->widget, SCI_SETSEL, s->anchor, MAX(pos, s->word_end));
}

bool pt_place_caret(PtSurface *s) {
    const intptr_t pos = position(s, SCI_POSITIONFROMPOINT, 0, 0);
    if (pos < 0)
        return false;
    gtk_widget_grab_focus(s->widget);
    send_message(s->widget, SCI_GOTOPOS, pos, 0);
    return true;
}

void pt_reveal_caret(GtkWidget *w) {
    send_message(w, SCI_SCROLLCARET, 0, 0);
}
