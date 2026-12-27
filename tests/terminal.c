// VTE is fed local sample text only. No shell or other child is launched.
#include "display.h"
#include <vte/vte.h>

int main(void) {
    start();
    GtkWidget *outer = gtk_scrolled_window_new(NULL, NULL);
    GtkScrolledWindow *scrolled = GTK_SCROLLED_WINDOW(outer);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *outside = gtk_button_new_with_label("Outside");
    gtk_container_add(GTK_CONTAINER(window), box);
    gtk_box_pack_start(GTK_BOX(box), outer, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), outside, FALSE, FALSE, 0);
    gtk_scrolled_window_set_kinetic_scrolling(scrolled, TRUE);
    GtkWidget *term = vte_terminal_new();
    gtk_container_add(GTK_CONTAINER(outer), term);
    show();
    CHECK(!gtk_scrolled_window_get_kinetic_scrolling(scrolled));
    gtk_widget_hide(term);
    CHECK(gtk_scrolled_window_get_kinetic_scrolling(scrolled));
    gtk_widget_show(term);
    CHECK(!gtk_scrolled_window_get_kinetic_scrolling(scrolled));
    for (int i = 0; i < 200; i++)
        vte_terminal_feed(VTE_TERMINAL(term), "demo line\r\n", -1);
    pump(180);
    GtkAdjustment *a = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(term));
    gtk_adjustment_set_value(a, 10);
    pump(70);
    const double before = gtk_adjustment_get_value(a);
    CHECK(gtk_adjustment_get_upper(a) - gtk_adjustment_get_page_size(a) > before + 10);
    touch(term, GDK_TOUCH_BEGIN, 100, 300);
    pump(30);
    touch(term, GDK_TOUCH_UPDATE, 100, 120);
    touch(term, GDK_TOUCH_END, 100, 120);
    CHECK(gtk_adjustment_get_value(a) > before);
    tap_at(term, 100, 120);
    expect(NULL);
    tap_at(term, 100, 120);
    expect("ime");
    vte_terminal_set_input_enabled(VTE_TERMINAL(term), FALSE);
    tap_at(term, 100, 120);
    expect(NULL);
    vte_terminal_set_input_enabled(VTE_TERMINAL(term), TRUE);
    tap_at(term, 100, 120);
    expect("ime");
    gtk_widget_grab_focus(outside);
    expect(blur);
    gtk_widget_hide(term);
    gtk_scrolled_window_set_kinetic_scrolling(scrolled, FALSE);
    gtk_widget_show(term);
    gtk_widget_hide(term);
    CHECK(!gtk_scrolled_window_get_kinetic_scrolling(scrolled));
    finish();
    printf("%u VTE checks passed\n", checks);
    return 0;
}
