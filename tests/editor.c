// Optional integration checks against a real Scintilla control.
#include "display.h"
#include <geany/scintilla/Scintilla.h>
#include <geany/scintilla/ScintillaWidget.h>

static GtkWidget *editor;

static intptr_t sci(unsigned msg, uintptr_t w, intptr_t l) {
    return scintilla_send_message(SCINTILLA(editor), msg, w, l);
}

static intptr_t get(unsigned msg) {
    return sci(msg, 0, 0);
}

static void drag(int dx, int dy) {
    touch(editor, GDK_TOUCH_BEGIN, 340, 310);
    for (int i = 1; i <= 6; ++i) {
        pump(14);
        touch(editor, GDK_TOUCH_UPDATE, 340 + i * dx / 6, 310 + i * dy / 6);
    }
    touch(editor, GDK_TOUCH_END, 340 + dx, 310 + dy);
}

static void fill(void) {
    GString *text = g_string_new(NULL);
    for (int i = 0; i < 320; i++) {
        g_string_append_printf(text, "line_%03d ", i);
        for (int n = 0; n < 18; ++n)
            g_string_append(text, "alpha_beta ");
        g_string_append_c(text, '\n');
    }
    sci(SCI_SETTEXT, 0, (intptr_t)text->str);
    g_string_free(text, TRUE);
    sci(SCI_SETMARGINWIDTHN, 0, 50);
    sci(SCI_SETMARGINWIDTHN, 1, 0);
    sci(SCI_SETMARGINWIDTHN, 2, 0);
    sci(SCI_SETSCROLLWIDTH, 4100, 0);
    sci(SCI_GOTOPOS, 0, 0);
    pump(100);
}

static void pan_and_brake(void) {
    const intptr_t caret = get(SCI_GETCURRENTPOS);
    const intptr_t top = get(SCI_GETFIRSTVISIBLELINE);
    drag(0, -210);
    const intptr_t released = get(SCI_GETFIRSTVISIBLELINE);
    CHECK(released > top);
    pump(55);
    const intptr_t coasting = get(SCI_GETFIRSTVISIBLELINE);
    CHECK(coasting > released);
    tap_at(editor, 210, 270);
    expect(NULL);
    CHECK(get(SCI_GETFIRSTVISIBLELINE) == coasting);
    CHECK(get(SCI_GETCURRENTPOS) == caret);
    CHECK(get(SCI_GETSELECTIONEMPTY));
}

static void long_lines(void) {
    sci(SCI_SETREADONLY, 1, 0);
    const intptr_t top = get(SCI_GETFIRSTVISIBLELINE);
    drag(-200, 0);
    CHECK(get(SCI_GETXOFFSET) > 0);
    tap_at(editor, 220, 200);
    expect(NULL);
    CHECK(get(SCI_GETFIRSTVISIBLELINE) == top);
    sci(SCI_SETXOFFSET, 0, 0);
}

static void hold_and_select(void) {
    const intptr_t line = get(SCI_GETFIRSTVISIBLELINE) + 2;
    const intptr_t start = sci(SCI_POSITIONFROMLINE, (uintptr_t)line, 0);
    const int x = (int)sci(SCI_POINTXFROMPOSITION, 0, start + 3);
    const int height = (int)get(SCI_TEXTHEIGHT);
    const int y = (int)sci(SCI_POINTYFROMPOSITION, 0, start) + height / 2;
    CHECK(x > 50 && y > 0);
    touch(editor, GDK_TOUCH_BEGIN, x, y);
    pump(490);
    CHECK(!get(SCI_GETSELECTIONEMPTY));
    CHECK(get(SCI_GETSELECTIONSTART) == start);
    const intptr_t end = get(SCI_GETSELECTIONEND);
    CHECK(end > start);
    touch(editor, GDK_TOUCH_UPDATE, x, y + 2 * height);
    touch(editor, GDK_TOUCH_END, x, y + 2 * height);
    CHECK(get(SCI_GETSELECTIONEND) > end);
    expect(NULL);
    CHECK(get(SCI_GETREADONLY));
    sci(SCI_SETREADONLY, 0, 0);
    tap_at(editor, x, y);
    expect("ime");
    CHECK(get(SCI_GETSELECTIONEMPTY));
}

static void find_area(GtkWidget *child, gpointer data) {
    if (GTK_IS_DRAWING_AREA(child))
        *(GtkWidget **)data = child;
}

static GdkPixbuf *capture(GtkWidget *area) {
    pump(96);
    int w = gtk_widget_get_allocated_width(area), h = gtk_widget_get_allocated_height(area);
    GdkPixbuf *view = gdk_pixbuf_get_from_window(gtk_widget_get_window(area), 0, 0, w, h);
    CHECK(view != NULL);
    return view;
}

// Compare against two reference frames separated by exactly one text row.
// Include the lower edge, where translation alone would leave a blank strip.
static void compare_rows(GdkPixbuf *base, GdkPixbuf *next, GdkPixbuf *sample, int delta, int line) {
    int w = gdk_pixbuf_get_width(base), h = gdk_pixbuf_get_height(base);
    int stride = gdk_pixbuf_get_rowstride(base), bytes = gdk_pixbuf_get_n_channels(base);
    CHECK(w == gdk_pixbuf_get_width(sample) && h == gdk_pixbuf_get_height(sample));
    CHECK(stride == gdk_pixbuf_get_rowstride(next) && stride == gdk_pixbuf_get_rowstride(sample));
    int errors = 0, edge = 0;
    for (int y = 0; y < h; y++) {
        int row = y + delta;
        const guchar *reference = row < h ? gdk_pixbuf_get_pixels(base) + row * stride
                                          : gdk_pixbuf_get_pixels(next) + (row - line) * stride;
        const guchar *actual = gdk_pixbuf_get_pixels(sample) + y * stride;
        for (int x = 0; x < w; ++x) {
            if (memcmp(actual + x * bytes, reference + x * bytes, 3) == 0)
                continue;
            ++errors;
            if (y >= h - line)
                ++edge;
        }
    }
    if (errors > w * h / 1000 || edge > w * line / 1000)
        fprintf(stderr, "Offset %d / %d, %d pixel mismatches (%d in last row)\n", delta, line,
                errors, edge);
    CHECK(errors <= w * h / 1000);
    CHECK(edge <= w * line / 1000);
}

static void pixels(GtkWidget *area, int zoom, gboolean buffered) {
    sci(SCI_SETCARETSTYLE, 0, 0);
    sci(SCI_SETBUFFEREDDRAW, (uintptr_t)buffered, 0);
    sci(SCI_SETZOOM, (uintptr_t)zoom, 0);
    pump(100);
    const int line = (int)get(SCI_TEXTHEIGHT);
    const intptr_t page = get(SCI_LINESONSCREEN), caret = get(SCI_GETCURRENTPOS);
    sci(SCI_SETFIRSTVISIBLELINE, 42, 0);
    GdkPixbuf *next = capture(area);
    sci(SCI_SETFIRSTVISIBLELINE, 41, 0);
    GdkPixbuf *base = capture(area);
    sci(SCI_SETFIRSTVISIBLELINE, 40, 0);
    pump(70);
    touch(editor, GDK_TOUCH_BEGIN, 310, 313);
    const int offsets[] = {1, line / 2, line - 1, 1};
    for (guint i = 0; i < G_N_ELEMENTS(offsets); i++) {
        int offset = offsets[i];
        touch(editor, GDK_TOUCH_UPDATE, 310, 313 - line - offset);
        GdkPixbuf *sample = capture(area);
        CHECK(get(SCI_GETFIRSTVISIBLELINE) == 41);
        compare_rows(base, next, sample, offset, line);
        g_object_unref(sample);
    }
    touch(editor, GDK_TOUCH_END, 310, 313 - line - 1);
    pump(150);
    CHECK(get(SCI_LINESONSCREEN) == page);
    CHECK(get(SCI_GETFIRSTVISIBLELINE) == 41);
    CHECK(get(SCI_GETCURRENTPOS) == caret && get(SCI_GETSELECTIONEMPTY));
    expect(NULL);
    g_object_unref(base);
    g_object_unref(next);
}

static void interrupt_and_resume(GtkWidget *area) {
    const intptr_t page = get(SCI_LINESONSCREEN), caret = get(SCI_GETCURRENTPOS);
    const int height = gtk_widget_get_allocated_height(area);
    const int line = (int)get(SCI_TEXTHEIGHT);
    sci(SCI_SETFIRSTVISIBLELINE, 51, 0);
    pump(60);
    touch(editor, GDK_TOUCH_BEGIN, 300, 304);
    touch(editor, GDK_TOUCH_UPDATE, 300, 298);
    pump(45);
    CHECK(gtk_widget_get_allocated_height(area) == height);
    CHECK(get(SCI_GETFIRSTVISIBLELINE) == 51);
    if (!g_getenv("PADTOUCH_ROWS"))
        CHECK(get(SCI_LINESONSCREEN) == page + 1);
    touch(editor, GDK_TOUCH_CANCEL, 300, 298);
    pump(150);
    CHECK(get(SCI_LINESONSCREEN) == page);
    CHECK(get(SCI_GETFIRSTVISIBLELINE) == 51);
    touch(editor, GDK_TOUCH_BEGIN, 300, 304);
    touch(editor, GDK_TOUCH_UPDATE, 300, 300 - line);
    pump(50);
    gtk_widget_hide(editor);
    pump(40);
    gtk_widget_show(editor);
    gtk_widget_grab_focus(editor);
    pump(100);
    CHECK(gtk_widget_get_allocated_height(area) == height);
    CHECK(get(SCI_LINESONSCREEN) == page);
    CHECK(get(SCI_GETCURRENTPOS) == caret);
    sci(SCI_SETFIRSTVISIBLELINE, 0, 0);
    drag(0, 150);
    pump(160);
    CHECK(get(SCI_GETFIRSTVISIBLELINE) == 0);
    CHECK(get(SCI_LINESONSCREEN) == page);
    sci(SCI_SETFIRSTVISIBLELINE, 315, 0);
    pump(60);
    drag(0, -120);
    pump(160);
    CHECK(get(SCI_GETFIRSTVISIBLELINE) + page >= get(SCI_GETLINECOUNT) - 1);
    CHECK(get(SCI_LINESONSCREEN) == page);
    CHECK(get(SCI_GETCURRENTPOS) == caret);
}

int main(void) {
    start();
    editor = scintilla_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *outside = gtk_button_new_with_label("Outside");
    gtk_container_add(GTK_CONTAINER(window), box);
    gtk_box_pack_start(GTK_BOX(box), editor, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), outside, FALSE, FALSE, 0);
    show();
    fill();
    pan_and_brake();
    long_lines();
    hold_and_select();
    gtk_widget_grab_focus(outside);
    expect(blur);
    gtk_widget_grab_focus(editor);
    GtkWidget *area = NULL;
    gtk_container_forall(GTK_CONTAINER(editor), find_area, &area);
    CHECK(area);
    if (!g_getenv("PADTOUCH_ROWS")) {
        pixels(area, 0, TRUE);
        pixels(area, 6, FALSE);
    }
    interrupt_and_resume(area);
    finish();
    printf("%u Scintilla checks passed\n", checks);
    return 0;
}
