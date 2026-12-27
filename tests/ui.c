#include "display.h"

int main(void) {
    start();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_add(GTK_CONTAINER(window), box);
    GtkWidget *a = gtk_entry_new(), *b = gtk_entry_new();
    // The data layout from an already loaded module may be incompatible.
    GtkWidget *owned = gtk_entry_new();
    g_object_set_data(G_OBJECT(owned), "pad.touch", GINT_TO_POINTER(1));
    gtk_box_pack_start(GTK_BOX(box), owned, FALSE, FALSE, 0);
    GtkWidget *button = gtk_button_new_with_label("Outside");
    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
    GtkWidget *text = gtk_text_view_new();
    gtk_scrolled_window_set_kinetic_scrolling(GTK_SCROLLED_WINDOW(scrolled), TRUE);
    gtk_container_add(GTK_CONTAINER(scrolled), text);
    gtk_box_pack_start(GTK_BOX(box), a, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), b, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), scrolled, TRUE, TRUE, 0);
    gtk_window_set_focus(GTK_WINDOW(window), a);
    show();
    CHECK(g_object_get_data(G_OBJECT(owned), "pad.touch") == GINT_TO_POINTER(1));
    gtk_widget_grab_focus(owned);
    tap_at(owned, 42, 20);
    expect(NULL);
    gtk_widget_grab_focus(a);
    expect(NULL);
    CHECK(gtk_scrolled_window_get_kinetic_scrolling(GTK_SCROLLED_WINDOW(scrolled)));

    // A physical key or a focus change supersedes a deferred touch request.
    tap_at(a, 42, 20);
    expect("ime");
    tap_at(a, 42, 20);
    gtk_widget_grab_focus(b);
    gtk_widget_grab_focus(a);
    expect(NULL);
    tap_at(a, 42, 20);
    GdkEvent *key = gdk_event_new(GDK_KEY_PRESS);
    key->key.window = g_object_ref(gtk_widget_get_window(a));
    key->key.keyval = GDK_KEY_Shift_L;
    gdk_event_set_device(
        key, gdk_seat_get_keyboard(gdk_display_get_default_seat(gdk_display_get_default())));
    gtk_widget_event(a, key);
    gdk_event_free(key);
    expect(NULL);

    // Switching between fields keeps the keyboard open. Leaving can cause
    // more than one focus-out event within a single frame.
    gtk_widget_grab_focus(b);
    expect(NULL);
    gtk_widget_grab_focus(a);
    gtk_widget_grab_focus(b);
    gtk_widget_grab_focus(button);
    expect(blur);
    gtk_widget_grab_focus(text);
    tap_at(text, 42, 20);
    expect("ime");

    tap_at(text, 42, 20);
    touch(text, GDK_TOUCH_BEGIN, 42, 20);
    touch(text, GDK_TOUCH_CANCEL, 42, 20);
    expect(NULL);
    tap_at(text, 42, 20);
    gtk_widget_hide(text);
    gtk_widget_show(text);
    gtk_widget_grab_focus(text);
    expect(NULL);
    tap_at(text, 42, 20);
    expect("ime");

    gtk_text_view_set_editable(GTK_TEXT_VIEW(text), FALSE);
    tap_at(text, 42, 20);
    expect(NULL);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text), TRUE);
    gtk_widget_grab_focus(a);
    gtk_editable_set_editable(GTK_EDITABLE(b), FALSE);
    gtk_widget_grab_focus(b);
    expect(blur);
    gtk_widget_grab_focus(text);
    touch(text, GDK_TOUCH_BEGIN, 90, 100);
    touch(text, GDK_TOUCH_UPDATE, 90, 45);
    touch(text, GDK_TOUCH_END, 90, 45);
    expect(NULL);
    tap_at(text, 42, 20);
    finish();
    printf("%u GTK focus and cancellation checks passed\n", checks);
}
