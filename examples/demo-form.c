// An isolated hint viewer. It never sends Android keyboard commands.
#include <gtk/gtk.h>
#include <glib-unix.h>
#include "probe.h"
#include <stdio.h>

static gboolean zh;
static const char *tr(const char *en, const char *cn) {
    return zh ? cn : en;
}
static const char *describe(const char *msg, ssize_t length) {
    if (length == 3 && !memcmp(msg, "ime", 3))
        return tr("Show keyboard", "请求弹出键盘");
    if (length < 5 || length > 14 || memcmp(msg, "blur", 4))
        return NULL;
    guint64 id = 0;
    for (ssize_t i = 4; i < length; ++i) {
        if (!g_ascii_isdigit(msg[i]))
            return NULL;
        id = id * 10 + (msg[i] - '0');
    }
    return id > 0 && id <= G_MAXUINT32 ? tr("Hide keyboard", "请求收起键盘") : NULL;
}

static gboolean read_hint(gint fd, GIOCondition cond, gpointer label) {
    static unsigned count;
    char msg[16];
    if (cond & (G_IO_HUP | G_IO_ERR | G_IO_NVAL))
        return G_SOURCE_REMOVE;
    ssize_t n;
    while ((n = recv(fd, msg, sizeof msg, MSG_DONTWAIT)) > 0) {
        const char *status = describe(msg, n);
        if (status) {
            char *display = g_strdup_printf("%u  ·  %s", ++count, status);
            gtk_label_set_text(GTK_LABEL(label), display);
            g_free(display);
            puts(status);
            fflush(stdout);
        }
    }
    return G_SOURCE_CONTINUE;
}
static void quit(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    gtk_main_quit();
}
static void leave(GtkButton *b, gpointer data) {
    (void)data;
    gtk_widget_grab_focus(GTK_WIDGET(b));
}
int main(int argc, char **argv) {
    Probe p;
    if (!probe_open(&p)) {
        fputs("Can't create a local test socket. Check TMPDIR.\n", stderr);
        return 2;
    }
    if (!gtk_init_check(&argc, &argv)) {
        fputs("Open an X11 display first.\n", stderr);
        probe_close(&p);
        return 1;
    }
    zh = g_str_has_prefix(g_get_language_names()[0], "zh");
    GtkWidget *w = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(w), "PadTouch  /  GTK 3");
    gtk_window_set_default_size(GTK_WINDOW(w), 860, 490);
    gtk_window_set_position(GTK_WINDOW(w), GTK_WIN_POS_CENTER);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_container_set_border_width(GTK_CONTAINER(box), 22);
    gtk_container_add(GTK_CONTAINER(w), box);
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);
    GtkWidget *head = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(head), tr("<b>Touch test</b>   ·   Only hints are displayed",
                                             "<b>触控测试</b>   ·   这里只显示键盘请求"));
    gtk_box_pack_start(GTK_BOX(row), head, FALSE, FALSE, 0);
    GtkWidget *state = gtk_label_new(tr("Tap an input", "请轻点输入框"));
    gtk_box_pack_end(GTK_BOX(row), state, FALSE, FALSE, 0);
    GtkWidget *inputs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_set_homogeneous(GTK_BOX(inputs), TRUE);
    gtk_box_pack_start(GTK_BOX(box), inputs, FALSE, FALSE, 0);
    const char *labels[] = {tr("First input", "输入框一"), tr("Second input", "输入框二"),
                            tr("Read only", "只读")};
    for (int i = 0; i < 3; i++) {
        GtkWidget *t = gtk_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(t), labels[i]);
        gtk_widget_set_size_request(t, 160, 60);
        if (i == 2)
            gtk_editable_set_editable(GTK_EDITABLE(t), FALSE);
        gtk_box_pack_start(GTK_BOX(inputs), t, TRUE, TRUE, 0);
    }
    GtkWidget *b = gtk_button_new_with_label(tr("Leave the input fields", "离开输入框"));
    gtk_widget_set_size_request(b, -1, 52);
    gtk_box_pack_start(GTK_BOX(box), b, FALSE, FALSE, 0);
    g_signal_connect(b, "clicked", G_CALLBACK(leave), NULL);
    GtkWidget *pane = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pane), GTK_POLICY_NEVER,
                                   GTK_POLICY_AUTOMATIC);
    GtkWidget *list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_NONE);
    for (int i = 1; i <= 90; i++) {
        char *txt = g_strdup_printf(
            "%02d    %s", i,
            tr("Swipe here to test GTK kinetic scrolling", "在这里滑动，体验 GTK 自带的惯性滚动"));
        GtkWidget *line = gtk_label_new(txt);
        g_free(txt);
        gtk_widget_set_size_request(line, -1, 46);
        gtk_label_set_xalign(GTK_LABEL(line), 0);
        gtk_container_add(GTK_CONTAINER(list), line);
    }
    gtk_container_add(GTK_CONTAINER(pane), list);
    gtk_box_pack_start(GTK_BOX(box), pane, TRUE, TRUE, 0);
    g_signal_connect(w, "destroy", G_CALLBACK(quit), NULL);
    guint watch = g_unix_fd_add(p.fd, G_IO_IN | G_IO_ERR | G_IO_HUP, read_hint, state);
    gtk_window_set_focus(GTK_WINDOW(w), b);
    gtk_widget_show_all(w);
    gtk_main();
    if (g_main_context_find_source_by_id(NULL, watch))
        g_source_remove(watch);
    probe_close(&p);
    return 0;
}
