/* nexiloop-lights: a GTK 3 module that gives the header bar's button group a hover state.
 *
 * GTK 3 never sets :hover on the box that holds the title buttons (it has no window of its
 * own), so "glyphs in all three lights while the pointer is on the group" cannot be written in
 * CSS alone. This module watches enter/leave on title buttons and puts the style class
 * "nx-lights-hover" on their box while the pointer is inside it, gaps included; the
 * window-controls stylesheet keys the hover glyphs on that class.
 * Loaded through GTK3_MODULES=nexiloop-lights (/usr/lib/environment.d/90-nexiloop-lights.conf);
 * NEXILOOP_LIGHTS_MODULE=0 turns it off. */
#include <gtk/gtk.h>

#define HOVER_CLASS "nx-lights-hover"

static gboolean is_title_button(GtkWidget *widget)
{
    return GTK_IS_BUTTON(widget)
        && gtk_style_context_has_class(gtk_widget_get_style_context(widget), "titlebutton");
}

static gboolean pointer_in(GtkWidget *from, GtkWidget *box, double x, double y)
{
    int bx = 0, by = 0;
    if (!gtk_widget_translate_coordinates(from, box, (int)x, (int)y, &bx, &by))
        return FALSE;
    GtkAllocation a;
    gtk_widget_get_allocation(box, &a);
    return bx >= 0 && by >= 0 && bx < a.width && by < a.height;
}

static void clear_boxes(GtkWidget *bar)
{
    GList *children = gtk_container_get_children(GTK_CONTAINER(bar));
    for (GList *l = children; l; l = l->next)
        if (GTK_IS_BOX(l->data))
            gtk_style_context_remove_class(gtk_widget_get_style_context(GTK_WIDGET(l->data)), HOVER_CLASS);
    g_list_free(children);
}

static gboolean crossing_hook(GSignalInvocationHint *hint, guint n_params, const GValue *params, gpointer data)
{
    (void)hint;
    (void)data;
    if (n_params < 2)
        return TRUE;
    GtkWidget *widget = g_value_get_object(&params[0]);
    GdkEvent *event = g_value_get_boxed(&params[1]);
    if (!widget || !event)
        return TRUE;
    const GdkEventCrossing *crossing = (const GdkEventCrossing *)event;
    /* The pointer leaving the header bar (not into one of its children) clears the group. */
    if (GTK_IS_HEADER_BAR(widget)) {
        if (crossing->type == GDK_LEAVE_NOTIFY && crossing->detail != GDK_NOTIFY_INFERIOR)
            clear_boxes(widget);
        return TRUE;
    }
    if (!is_title_button(widget))
        return TRUE;
    GtkWidget *box = gtk_widget_get_parent(widget);
    if (!box)
        return TRUE;
    GtkStyleContext *style = gtk_widget_get_style_context(box);
    if (crossing->type == GDK_ENTER_NOTIFY)
        gtk_style_context_add_class(style, HOVER_CLASS);
    else if (crossing->type == GDK_LEAVE_NOTIFY && !pointer_in(widget, box, crossing->x, crossing->y))
        gtk_style_context_remove_class(style, HOVER_CLASS);
    return TRUE;
}

G_MODULE_EXPORT void gtk_module_init(gint *argc, gchar ***argv)
{
    (void)argc;
    (void)argv;
    const gchar *off = g_getenv("NEXILOOP_LIGHTS_MODULE");
    if (off && g_str_equal(off, "0"))
        return;
    g_type_class_unref(g_type_class_ref(GTK_TYPE_BUTTON));
    g_type_class_unref(g_type_class_ref(GTK_TYPE_HEADER_BAR));
    g_signal_add_emission_hook(g_signal_lookup("enter-notify-event", GTK_TYPE_WIDGET), 0, crossing_hook, NULL, NULL);
    g_signal_add_emission_hook(g_signal_lookup("leave-notify-event", GTK_TYPE_WIDGET), 0, crossing_hook, NULL, NULL);
}

G_MODULE_EXPORT const gchar *g_module_check_init(GModule *module)
{
    /* Stay loaded: the emission hooks point into this library. */
    g_module_make_resident(module);
    return NULL;
}
