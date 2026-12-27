#pragma once
#include <gtk/gtk.h>

// Optional sub-line translation for Scintilla's GTK 3 drawing area.
typedef struct PtViewport PtViewport;
PtViewport *pt_viewport_begin(GtkWidget *editor, int line_height);
void pt_viewport_end(PtViewport **view);
int pt_viewport_offset(const PtViewport *view);
void pt_viewport_paint(PtViewport *view, int offset);
gboolean pt_viewport_room(PtViewport *view, int lines);
