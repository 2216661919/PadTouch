#pragma once
#include "pan.h"
#include "viewport.h"
#include <gtk/gtk.h>

typedef enum { PT_OTHER, PT_NATIVE, PT_EDITOR, PT_TERMINAL } PtKind;
typedef struct {
    GtkWidget *widget;
    PtViewport *viewport;
    gint64 align_start;
    double align_from;
    bool braked;
    PtKind kind;
    int x_limit;
    int line_height;
    double x, y, remainder;
    intptr_t anchor, word_end;
} PtSurface;

PtKind pt_kind(GtkWidget *widget);
bool pt_writable(GtkWidget *widget);
bool pt_in_margin(GtkWidget *widget, double x);
bool pt_prepare(PtSurface *surface, PtAxis axis);
bool pt_scroll(PtSurface *surface, PtAxis axis, double pixels);
bool pt_align(PtSurface *surface, gint64 now);
bool pt_select_word(PtSurface *surface);
void pt_extend_selection(PtSurface *surface, double x, double y);
bool pt_place_caret(PtSurface *surface);
void pt_reveal_caret(GtkWidget *widget);
