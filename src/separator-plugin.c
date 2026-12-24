#include <math.h>

#include <gtk/gtk.h>
#include <libxfce4panel/libxfce4panel.h>
#include <libxfce4util/libxfce4util.h>

#include "separator-config.h"

#define SEP_DATA_KEY "custom-separator-data"
/* What the separator of XFCE asks for. The panel shares the free space in
 * proportion to the requests, so with this both kinds get the same. */
#define EXPAND_REQUEST 8

#define PROJECT_URL  "https://github.com/ferdcard-ux/panel-separator"

typedef struct {
    XfcePanelPlugin *plugin;
    GtkWidget *drawing_area;
    SepConfig config;

    GtkWidget *panel;       /* container of the plugins, only used to center */
    guint center_idle;
    gint center_width;

    /* Only valid while the settings dialog is open */
    GtkWidget *dialog;
    SepConfig saved;
    GtkWidget *expand_check;
    GtkWidget *center_check;
    GtkWidget *width_spin;
    GtkWidget *style_combo;
    GtkWidget *thickness_spin;
    GtkWidget *length_scale;
    GtkWidget *theme_check;
    GtkWidget *color_button;
    GtkWidget *opacity_scale;
} SeparatorData;

/* In deskbar mode the panel is vertical too, although the orientation of its
 * plugins is horizontal, so look at the mode. */
static gboolean
panel_is_horizontal (SeparatorData *sep)
{
    return xfce_panel_plugin_get_mode (sep->plugin) == XFCE_PANEL_PLUGIN_MODE_HORIZONTAL;
}

static void queue_center (SeparatorData *sep);

static void
apply_config (SeparatorData *sep)
{
    gboolean expand = sep->config.auto_expand && !sep->config.center;
    gint width = expand ? EXPAND_REQUEST : sep->config.width;

    if (sep->config.center)
        width = sep->center_width;

    if (panel_is_horizontal (sep))
        gtk_widget_set_size_request (sep->drawing_area, width, -1);
    else
        gtk_widget_set_size_request (sep->drawing_area, -1, width);

    xfce_panel_plugin_set_expand (sep->plugin, expand);
    gtk_widget_queue_draw (sep->drawing_area);
    queue_center (sep);
}

/* The width that puts the item after the separator in the middle of the panel.
 * It depends on what the panel gave to the items before it, so it is worked
 * out again whenever the panel shares its space. */
static gboolean
center_next (gpointer data)
{
    SeparatorData *sep = data;
    gboolean horizontal = panel_is_horizontal (sep);
    GtkAllocation panel, own, next;
    GList *items, *item;
    gint width;

    sep->center_idle = 0;
    if (!sep->config.center || sep->panel == NULL)
        return G_SOURCE_REMOVE;

    items = gtk_container_get_children (GTK_CONTAINER (sep->panel));
    item = g_list_find (items, sep->plugin);
    if (item == NULL || item->next == NULL) {
        g_list_free (items);
        return G_SOURCE_REMOVE;
    }
    gtk_widget_get_allocation (sep->panel, &panel);
    gtk_widget_get_allocation (GTK_WIDGET (sep->plugin), &own);
    gtk_widget_get_allocation (item->next->data, &next);
    g_list_free (items);

    if (horizontal)
        width = panel.x + (panel.width - next.width) / 2 - own.x;
    else
        width = panel.y + (panel.height - next.height) / 2 - own.y;
    width = MAX (width, SEP_WIDTH_MIN);

    if (width != sep->center_width) {
        sep->center_width = width;
        apply_config (sep);
    }
    return G_SOURCE_REMOVE;
}

static void
queue_center (SeparatorData *sep)
{
    /* After the panel has shared its space and before it paints */
    if (sep->config.center && sep->center_idle == 0)
        sep->center_idle = g_idle_add_full (GDK_PRIORITY_REDRAW - 5, center_next, sep, NULL);
}

static void
on_hierarchy_changed (GtkWidget *widget, GtkWidget *previous, SeparatorData *sep)
{
    GtkWidget *parent = gtk_widget_get_parent (widget);

    if (parent == sep->panel)
        return;
    if (sep->panel != NULL) {
        g_signal_handlers_disconnect_by_data (sep->panel, sep);
        g_object_remove_weak_pointer (G_OBJECT (sep->panel), (gpointer *) &sep->panel);
    }
    sep->panel = parent;
    if (parent != NULL) {
        g_object_add_weak_pointer (G_OBJECT (parent), (gpointer *) &sep->panel);
        g_signal_connect_swapped (parent, "size-allocate", G_CALLBACK (queue_center), sep);
    }
}

static gboolean
on_draw (GtkWidget *widget, cairo_t *cr, gpointer data)
{
    SeparatorData *sep = data;
    const SepConfig *config = &sep->config;
    gdouble along = gtk_widget_get_allocated_width (widget);
    gdouble across = gtk_widget_get_allocated_height (widget);
    gdouble thickness, start, end, center, pos;
    GdkRGBA color = config->color;

    if (config->style == SEP_STYLE_TRANSPARENT)
        return TRUE;

    if (config->theme_color) {
        GtkStyleContext *context = gtk_widget_get_style_context (widget);
        gtk_style_context_get_color (context, gtk_style_context_get_state (context), &color);
    }
    color.alpha *= config->opacity / 100.0;
    gdk_cairo_set_source_rgba (cr, &color);

    /* Everything below is painted for a horizontal panel: x runs along the
     * panel and y across it. Swap the axes for a vertical one. */
    if (!panel_is_horizontal (sep)) {
        cairo_matrix_t swap = { 0, 1, 1, 0, 0, 0 };
        gdouble tmp = along;

        along = across;
        across = tmp;
        cairo_transform (cr, &swap);
    }

    start = floor (across * (100 - config->length) / 200.0);
    end = across - start;

    if (config->style == SEP_STYLE_SOLID) {
        cairo_rectangle (cr, 0, start, along, end - start);
        cairo_fill (cr);
        return TRUE;
    }

    thickness = MIN (config->thickness, along);
    center = floor ((along - thickness) / 2);

    switch (config->style) {
    case SEP_STYLE_LINE:
        cairo_rectangle (cr, center, start, thickness, end - start);
        break;

    case SEP_STYLE_DASHED:
        for (pos = start; pos < end; pos += 6)
            cairo_rectangle (cr, center, pos, thickness, MIN (3, end - pos));
        break;

    case SEP_STYLE_DOTS: {
        gdouble step = thickness * 2 + 1;
        gint count = MAX (1, (gint) ((end - start + thickness + 1) / step));

        pos = start + ((end - start) - (count * step - thickness - 1)) / 2;
        for (; count > 0; count--, pos += step) {
            cairo_new_sub_path (cr);
            cairo_arc (cr, center + thickness / 2, pos + thickness / 2,
                       thickness / 2, 0, 2 * G_PI);
        }
        break;
    }

    default:
        break;
    }
    cairo_fill (cr);

    return TRUE;
}

static gboolean
on_size_changed (XfcePanelPlugin *plugin, gint size, SeparatorData *sep)
{
    apply_config (sep);
    return TRUE;
}

static void
on_mode_changed (XfcePanelPlugin *plugin, XfcePanelPluginMode mode, SeparatorData *sep)
{
    apply_config (sep);
}

static void
on_removed (XfcePanelPlugin *plugin, SeparatorData *sep)
{
    gchar *path = sep_config_default_path ();
    GError *error = NULL;

    /* The panel reuses the IDs: do not leave settings for the next plugin */
    if (!sep_config_remove (path, xfce_panel_plugin_get_unique_id (plugin), &error)) {
        g_warning ("custom-separator: could not clean up %s: %s", path, error->message);
        g_error_free (error);
    }
    g_free (path);
}

static void
on_free_data (XfcePanelPlugin *plugin, SeparatorData *sep)
{
    if (sep->dialog != NULL)
        gtk_widget_destroy (sep->dialog);
    if (sep->center_idle != 0)
        g_source_remove (sep->center_idle);
    g_signal_handlers_disconnect_by_func (plugin, on_hierarchy_changed, sep);
    if (sep->panel != NULL) {
        g_signal_handlers_disconnect_by_data (sep->panel, sep);
        g_object_remove_weak_pointer (G_OBJECT (sep->panel), (gpointer *) &sep->panel);
        sep->panel = NULL;
    }
    sep->config.center = FALSE;
}

static void
update_sensitivity (SeparatorData *sep)
{
    SepStyle style = sep->config.style;
    gboolean painted = style != SEP_STYLE_TRANSPARENT;

    gtk_widget_set_sensitive (sep->expand_check, !sep->config.center);
    gtk_widget_set_sensitive (sep->width_spin, !sep->config.auto_expand && !sep->config.center);
    gtk_widget_set_sensitive (sep->thickness_spin, painted && style != SEP_STYLE_SOLID);
    gtk_widget_set_sensitive (sep->length_scale, painted);
    gtk_widget_set_sensitive (sep->theme_check, painted);
    gtk_widget_set_sensitive (sep->color_button, painted && !sep->config.theme_color);
    gtk_widget_set_sensitive (sep->opacity_scale, painted);
}

/* Every control updates the panel right away, but nothing is written until
 * the dialog is accepted */
static void
on_control_changed (SeparatorData *sep)
{
    SepConfig *config = &sep->config;

    config->auto_expand = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (sep->expand_check));
    config->center = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (sep->center_check));
    config->width = gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (sep->width_spin));
    config->style = gtk_combo_box_get_active (GTK_COMBO_BOX (sep->style_combo));
    config->thickness = gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (sep->thickness_spin));
    config->length = gtk_range_get_value (GTK_RANGE (sep->length_scale));
    config->theme_color = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (sep->theme_check));
    gtk_color_chooser_get_rgba (GTK_COLOR_CHOOSER (sep->color_button), &config->color);
    config->opacity = gtk_range_get_value (GTK_RANGE (sep->opacity_scale));

    update_sensitivity (sep);
    apply_config (sep);
}

static void
on_configure_response (GtkWidget *dialog, gint response, SeparatorData *sep)
{
    if (response == GTK_RESPONSE_OK) {
        gchar *path = sep_config_default_path ();
        GError *error = NULL;

        /* Take a number that is still being typed */
        gtk_spin_button_update (GTK_SPIN_BUTTON (sep->width_spin));
        gtk_spin_button_update (GTK_SPIN_BUTTON (sep->thickness_spin));

        if (!sep_config_save (&sep->config, path,
                              xfce_panel_plugin_get_unique_id (sep->plugin), &error)) {
            g_warning ("custom-separator: could not save %s: %s", path, error->message);
            g_error_free (error);
        }
        g_free (path);
    } else {
        sep->config = sep->saved;
        apply_config (sep);
    }
    gtk_widget_destroy (dialog);
}

static void
on_dialog_destroy (GtkWidget *dialog, SeparatorData *sep)
{
    sep->dialog = NULL;
    xfce_panel_plugin_unblock_menu (sep->plugin);
}

static void
add_row (GtkGrid *grid, gint row, const gchar *text, GtkWidget *control)
{
    if (text != NULL) {
        GtkWidget *label = gtk_label_new_with_mnemonic (text);

        gtk_label_set_mnemonic_widget (GTK_LABEL (label), control);
        gtk_widget_set_halign (label, GTK_ALIGN_START);
        gtk_grid_attach (grid, label, 0, row, 1, 1);
        gtk_widget_set_hexpand (control, TRUE);
        gtk_grid_attach (grid, control, 1, row, 1, 1);
    } else {
        gtk_grid_attach (grid, control, 0, row, 2, 1);
    }
}

static GtkWidget *
percent_scale_new (gint min, gint value)
{
    GtkWidget *scale = gtk_scale_new_with_range (GTK_ORIENTATION_HORIZONTAL, min, 100, 5);

    gtk_scale_set_value_pos (GTK_SCALE (scale), GTK_POS_RIGHT);
    gtk_range_set_value (GTK_RANGE (scale), value);
    return scale;
}

static void
on_configure (XfcePanelPlugin *plugin, SeparatorData *sep)
{
    const SepConfig *config = &sep->config;
    GtkWidget *dialog, *widget;
    GtkComboBoxText *combo;
    GtkGrid *grid;

    if (sep->dialog != NULL) {
        gtk_window_present (GTK_WINDOW (sep->dialog));
        return;
    }

    dialog = gtk_dialog_new_with_buttons (_("Separator Settings"), NULL, 0,
                                          _("_Cancel"), GTK_RESPONSE_CANCEL,
                                          _("_OK"), GTK_RESPONSE_OK,
                                          NULL);
    gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
    gtk_window_set_default_size (GTK_WINDOW (dialog), 380, -1);
    gtk_window_set_position (GTK_WINDOW (dialog), GTK_WIN_POS_CENTER);
    gtk_window_set_icon_name (GTK_WINDOW (dialog), "org.xfce.panel.separator");

    widget = gtk_grid_new ();
    grid = GTK_GRID (widget);
    gtk_grid_set_column_spacing (grid, 12);
    gtk_grid_set_row_spacing (grid, 8);
    gtk_container_set_border_width (GTK_CONTAINER (grid), 12);
    gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                        widget, TRUE, TRUE, 0);

    sep->expand_check = gtk_check_button_new_with_mnemonic (_("_Expand to fill the available space"));
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (sep->expand_check), config->auto_expand);
    add_row (grid, 0, NULL, sep->expand_check);

    sep->center_check = gtk_check_button_new_with_mnemonic (_("_Center the next item in the panel"));
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (sep->center_check), config->center);
    add_row (grid, 1, NULL, sep->center_check);

    sep->width_spin = gtk_spin_button_new_with_range (SEP_WIDTH_MIN, SEP_WIDTH_MAX, 1);
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (sep->width_spin), config->width);
    gtk_entry_set_activates_default (GTK_ENTRY (sep->width_spin), TRUE);
    add_row (grid, 2, _("_Width (px):"), sep->width_spin);

    sep->style_combo = gtk_combo_box_text_new ();
    combo = GTK_COMBO_BOX_TEXT (sep->style_combo);
    /* Same order as SepStyle */
    gtk_combo_box_text_append_text (combo, _("Transparent"));
    gtk_combo_box_text_append_text (combo, _("Solid"));
    gtk_combo_box_text_append_text (combo, _("Line"));
    gtk_combo_box_text_append_text (combo, _("Dashed line"));
    gtk_combo_box_text_append_text (combo, _("Dots"));
    gtk_combo_box_set_active (GTK_COMBO_BOX (combo), config->style);
    add_row (grid, 3, _("_Style:"), sep->style_combo);

    sep->thickness_spin = gtk_spin_button_new_with_range (SEP_THICKNESS_MIN, SEP_THICKNESS_MAX, 1);
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (sep->thickness_spin), config->thickness);
    gtk_entry_set_activates_default (GTK_ENTRY (sep->thickness_spin), TRUE);
    add_row (grid, 4, _("_Thickness (px):"), sep->thickness_spin);

    sep->length_scale = percent_scale_new (SEP_LENGTH_MIN, config->length);
    add_row (grid, 5, _("_Length (%):"), sep->length_scale);

    sep->theme_check = gtk_check_button_new_with_mnemonic (_("Use the _panel text color"));
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (sep->theme_check), config->theme_color);
    add_row (grid, 6, NULL, sep->theme_check);

    sep->color_button = gtk_color_button_new_with_rgba (&config->color);
    add_row (grid, 7, _("C_olor:"), sep->color_button);

    sep->opacity_scale = percent_scale_new (0, config->opacity);
    add_row (grid, 8, _("Op_acity (%):"), sep->opacity_scale);

    sep->saved = sep->config;
    sep->dialog = dialog;
    update_sensitivity (sep);
    xfce_panel_plugin_block_menu (plugin);

    g_signal_connect_swapped (sep->expand_check, "toggled", G_CALLBACK (on_control_changed), sep);
    g_signal_connect_swapped (sep->center_check, "toggled", G_CALLBACK (on_control_changed), sep);
    g_signal_connect_swapped (sep->width_spin, "value-changed", G_CALLBACK (on_control_changed), sep);
    g_signal_connect_swapped (sep->style_combo, "changed", G_CALLBACK (on_control_changed), sep);
    g_signal_connect_swapped (sep->thickness_spin, "value-changed", G_CALLBACK (on_control_changed), sep);
    g_signal_connect_swapped (sep->length_scale, "value-changed", G_CALLBACK (on_control_changed), sep);
    g_signal_connect_swapped (sep->theme_check, "toggled", G_CALLBACK (on_control_changed), sep);
    g_signal_connect_swapped (sep->color_button, "color-set", G_CALLBACK (on_control_changed), sep);
    g_signal_connect_swapped (sep->opacity_scale, "value-changed", G_CALLBACK (on_control_changed), sep);
    g_signal_connect (dialog, "response", G_CALLBACK (on_configure_response), sep);
    g_signal_connect (dialog, "destroy", G_CALLBACK (on_dialog_destroy), sep);

    gtk_widget_show_all (dialog);
}

static void
on_about (XfcePanelPlugin *plugin, SeparatorData *sep)
{
    const gchar *authors[] = { "ferdcard", NULL };

    gtk_show_about_dialog (NULL,
                           "program-name", _("Custom Separator"),
                           "logo-icon-name", "org.xfce.panel.separator",
                           "version", PACKAGE_VERSION,
                           "comments", _("A configurable separator for the panel"),
                           "website", PROJECT_URL,
                           "copyright", "Copyright © 2026 ferdcard",
                           "license-type", GTK_LICENSE_GPL_2_0,
                           "authors", authors,
                           NULL);
}

static void
construct (XfcePanelPlugin *plugin)
{
    SeparatorData *sep = g_new0 (SeparatorData, 1);
    gchar *path = sep_config_default_path ();
    GError *error = NULL;

    /* Not xfce_textdomain(): the plugin runs inside the panel and that would
     * replace its default domain */
    bindtextdomain (GETTEXT_PACKAGE, LOCALEDIR);
    bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");

    sep->plugin = plugin;
    sep->center_width = SEP_WIDTH_MIN;
    g_object_set_data_full (G_OBJECT (plugin), SEP_DATA_KEY, sep, g_free);

    if (!sep_config_load (&sep->config, path,
                          xfce_panel_plugin_get_unique_id (plugin), &error)) {
        g_warning ("custom-separator: could not read %s: %s", path, error->message);
        g_error_free (error);
    }
    g_free (path);

    sep->drawing_area = gtk_drawing_area_new ();
    g_signal_connect (sep->drawing_area, "draw", G_CALLBACK (on_draw), sep);
    gtk_container_add (GTK_CONTAINER (plugin), sep->drawing_area);
    gtk_widget_show (sep->drawing_area);

    g_signal_connect (plugin, "parent-set", G_CALLBACK (on_hierarchy_changed), sep);
    g_signal_connect (plugin, "size-changed", G_CALLBACK (on_size_changed), sep);
    g_signal_connect (plugin, "mode-changed", G_CALLBACK (on_mode_changed), sep);
    g_signal_connect (plugin, "configure-plugin", G_CALLBACK (on_configure), sep);
    g_signal_connect (plugin, "about", G_CALLBACK (on_about), sep);
    g_signal_connect (plugin, "removed", G_CALLBACK (on_removed), sep);
    g_signal_connect (plugin, "free-data", G_CALLBACK (on_free_data), sep);
    xfce_panel_plugin_menu_show_configure (plugin);
    xfce_panel_plugin_menu_show_about (plugin);

    /* The panel sets the size before the plugin exists, and what nobody
     * handles becomes a minimum of one square. It is already in the panel. */
    gtk_widget_set_size_request (GTK_WIDGET (plugin), -1, -1);
    on_hierarchy_changed (GTK_WIDGET (plugin), NULL, sep);
    apply_config (sep);
}

XFCE_PANEL_PLUGIN_REGISTER (construct)
