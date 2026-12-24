/* Loads the compiled plugin the way the panel does and drives it.
 * Run it with "make check-plugin", never on a real desktop. */

#include <string.h>

#include <gmodule.h>
#include <gtk/gtk.h>
#include <libxfce4panel/libxfce4panel.h>
#include <libxfce4panel/xfce-panel-plugin-provider.h>

#include "separator-config.h"

typedef XfcePanelPlugin *(*ConstructFunc) (const gchar *, gint, const gchar *,
                                           const gchar *, gchar **, GdkScreen *);

#define PLUGIN_ID 5
#define PANEL     24

static ConstructFunc construct;

typedef struct {
    GtkWidget *window;
    XfcePanelPlugin *plugin;
    GtkWidget *area;
    gint last_expand;   /* last expand request received by the panel */
} Panel;

static void
flush (void)
{
    gint64 end = g_get_monotonic_time () + 100 * G_TIME_SPAN_MILLISECOND;

    while (g_get_monotonic_time () < end) {
        while (gtk_events_pending ())
            gtk_main_iteration ();
        g_usleep (2000);
    }
}

static void
on_provider_signal (XfcePanelPluginProvider *provider, guint signal, Panel *panel)
{
    if (signal == PROVIDER_SIGNAL_EXPAND_PLUGIN)
        panel->last_expand = TRUE;
    else if (signal == PROVIDER_SIGNAL_COLLAPSE_PLUGIN)
        panel->last_expand = FALSE;
}

static void
write_config (const gchar *text)
{
    gchar *path = sep_config_default_path ();

    g_assert_true (g_file_set_contents (path, text, -1, NULL));
    g_free (path);
}

static SepConfig
read_config (void)
{
    gchar *path = sep_config_default_path ();
    SepConfig config;

    g_assert_true (sep_config_load (&config, path, PLUGIN_ID, NULL));
    g_free (path);
    return config;
}

static void
panel_open_in (Panel *panel, GtkWidget *box, XfcePanelPluginMode mode, const gchar *config)
{
    XfcePanelPluginProvider *provider;

    write_config (config);

    panel->last_expand = -1;
    panel->plugin = construct ("custom-separator", PLUGIN_ID, "Custom Separator",
                               "", NULL, gdk_screen_get_default ());
    g_assert_nonnull (panel->plugin);
    g_signal_connect (panel->plugin, "provider-signal", G_CALLBACK (on_provider_signal), panel);

    panel->window = gtk_offscreen_window_new ();
    if (box != NULL) {
        gtk_container_add (GTK_CONTAINER (panel->window), box);
        gtk_widget_show (box);
        gtk_box_pack_start (GTK_BOX (box), GTK_WIDGET (panel->plugin), FALSE, FALSE, 0);
    } else {
        gtk_container_add (GTK_CONTAINER (panel->window), GTK_WIDGET (panel->plugin));
    }

    provider = XFCE_PANEL_PLUGIN_PROVIDER (panel->plugin);
    xfce_panel_plugin_provider_set_mode (provider, mode);
    xfce_panel_plugin_provider_set_size (provider, PANEL);
    xfce_panel_plugin_provider_set_locked (provider, FALSE);
    gtk_widget_show (GTK_WIDGET (panel->plugin));
    gtk_widget_show (panel->window);
    flush ();

    panel->area = gtk_bin_get_child (GTK_BIN (panel->plugin));
    g_assert_true (GTK_IS_DRAWING_AREA (panel->area));
}

static void
panel_open (Panel *panel, XfcePanelPluginMode mode, const gchar *config)
{
    panel_open_in (panel, NULL, mode, config);
}

static void
panel_close (Panel *panel)
{
    gtk_widget_destroy (panel->window);
    flush ();
}

static void
assert_request (Panel *panel, gint width, gint height)
{
    gint w, h;

    gtk_widget_get_size_request (panel->area, &w, &h);
    g_assert_cmpint (w, ==, width);
    g_assert_cmpint (h, ==, height);
}

/* Paints the separator at the given size and counts the covered pixels */
static gint
painted (Panel *panel, gint width, gint height, const gchar *name)
{
    const gchar *dir = g_getenv ("SCREENSHOT_DIR");
    cairo_surface_t *surface;
    cairo_t *cr;
    guchar *data;
    gint x, y, stride, count = 0;

    gtk_widget_set_size_request (GTK_WIDGET (panel->plugin), width, height);
    flush ();
    g_assert_cmpint (gtk_widget_get_allocated_width (panel->area), ==, width);
    g_assert_cmpint (gtk_widget_get_allocated_height (panel->area), ==, height);

    surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
    cr = cairo_create (surface);
    gtk_widget_draw (panel->area, cr);
    cairo_destroy (cr);
    cairo_surface_flush (surface);

    data = cairo_image_surface_get_data (surface);
    stride = cairo_image_surface_get_stride (surface);
    for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
            count += (((guint32 *) (void *) (data + y * stride))[x] >> 24) != 0;

    if (dir != NULL) {
        gchar *path = g_strdup_printf ("%s/%s.png", dir, name);
        cairo_surface_write_to_png (surface, path);
        g_free (path);
    }
    cairo_surface_destroy (surface);
    return count;
}

/* Rows of the settings grid */
enum { ROW_EXPAND, ROW_CENTER, ROW_WIDTH, ROW_STYLE };

static GtkWidget *
control (GtkWidget *dialog, gint row)
{
    GList *children = gtk_container_get_children (
        GTK_CONTAINER (gtk_dialog_get_content_area (GTK_DIALOG (dialog))));
    GtkGrid *grid = GTK_GRID (children->data);

    g_list_free (children);
    return gtk_grid_get_child_at (grid, row <= ROW_CENTER ? 0 : 1, row);
}

static GtkWidget *
find_dialog (void)
{
    GList *windows = gtk_window_list_toplevels ();
    GtkWidget *dialog = NULL;
    GList *l;

    for (l = windows; l != NULL; l = l->next)
        if (GTK_IS_DIALOG (l->data) && gtk_widget_get_visible (l->data))
            dialog = l->data;
    g_list_free (windows);
    return dialog;
}

static GtkWidget *
open_dialog (Panel *panel)
{
    GtkWidget *dialog;

    xfce_panel_plugin_provider_show_configure (XFCE_PANEL_PLUGIN_PROVIDER (panel->plugin));
    flush ();
    dialog = find_dialog ();
    g_assert_nonnull (dialog);
    return dialog;
}

static void
test_fixed_width (void)
{
    Panel panel;

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL, "[5]\nwidth=40\n");
    assert_request (&panel, 40, -1);
    g_assert_false (xfce_panel_plugin_get_expand (panel.plugin));
    g_assert_true (panel.last_expand != TRUE);
    panel_close (&panel);
}

/* Narrower than the panel is tall */
static void
test_narrow (void)
{
    Panel panel;

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL, "[5]\nwidth=6\n");
    g_assert_cmpint (gtk_widget_get_allocated_width (GTK_WIDGET (panel.plugin)), ==, 6);
    panel_close (&panel);
}

static void
test_expand (void)
{
    Panel panel;

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL,
                "[5]\nwidth=390\nauto_expand=true\n");
    g_assert_cmpint (panel.last_expand, ==, TRUE);
    g_assert_true (xfce_panel_plugin_get_expand (panel.plugin));
    /* Same as the separator of XFCE: with less the panel leaves it at 1 px */
    assert_request (&panel, 8, -1);
    panel_close (&panel);
}

static void
test_orientation (void)
{
    XfcePanelPluginProvider *provider;
    Panel panel;

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_VERTICAL, "[5]\nwidth=40\n");
    provider = XFCE_PANEL_PLUGIN_PROVIDER (panel.plugin);
    assert_request (&panel, -1, 40);
    xfce_panel_plugin_provider_set_mode (provider, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL);
    assert_request (&panel, 40, -1);
    xfce_panel_plugin_provider_set_mode (provider, XFCE_PANEL_PLUGIN_MODE_DESKBAR);
    assert_request (&panel, -1, 40);
    panel_close (&panel);
}

static void
test_styles (void)
{
    static const struct { const gchar *name; gint pixels; } cases[] = {
        { "transparent", 0 },
        { "solid", 9 * 24 },
        { "line", 3 * 24 },
        { "dashed", 3 * 12 },
        { "dots", -1 },
    };
    guint i;

    for (i = 0; i < G_N_ELEMENTS (cases); i++) {
        gchar *config = g_strdup_printf ("[5]\nwidth=9\nthickness=3\nstyle=%s\n", cases[i].name);
        gchar *vertical = g_strconcat (cases[i].name, "-vertical", NULL);
        Panel panel;
        gint across, down;

        panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL, config);
        across = painted (&panel, 9, 24, cases[i].name);
        panel_close (&panel);

        panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_VERTICAL, config);
        down = painted (&panel, 24, 9, vertical);
        panel_close (&panel);

        if (cases[i].pixels >= 0)
            g_assert_cmpint (across, ==, cases[i].pixels);
        else
            g_assert_cmpint (across, >, 0);
        g_assert_cmpint (across, ==, down);
        g_free (vertical);
        g_free (config);
    }
}

static void
test_length_and_opacity (void)
{
    Panel panel;

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL,
                "[5]\nwidth=9\nstyle=solid\nlength=50\n");
    g_assert_cmpint (painted (&panel, 9, 24, "half-length"), ==, 9 * 12);
    panel_close (&panel);

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL,
                "[5]\nwidth=9\nstyle=solid\nopacity=0\n");
    g_assert_cmpint (painted (&panel, 9, 24, "opacity-0"), ==, 0);
    panel_close (&panel);
}

static void
test_dialog_accept (void)
{
    GtkWidget *dialog;
    SepConfig config;
    Panel panel;

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL, "[5]\nwidth=10\n[8]\nwidth=80\n");
    dialog = open_dialog (&panel);

    if (g_getenv ("SCREENSHOT_DIR") != NULL) {
        gchar *path = g_build_filename (g_getenv ("SCREENSHOT_DIR"), "dialog.png", NULL);
        cairo_surface_t *surface;
        cairo_t *cr;

        gtk_combo_box_set_active (GTK_COMBO_BOX (control (dialog, ROW_STYLE)), SEP_STYLE_LINE);
        flush ();
        surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                              gtk_widget_get_allocated_width (dialog),
                                              gtk_widget_get_allocated_height (dialog));
        cr = cairo_create (surface);
        gtk_widget_draw (dialog, cr);
        cairo_destroy (cr);
        cairo_surface_write_to_png (surface, path);
        cairo_surface_destroy (surface);
        g_free (path);
    }

    gtk_spin_button_set_value (GTK_SPIN_BUTTON (control (dialog, ROW_WIDTH)), 25);
    gtk_combo_box_set_active (GTK_COMBO_BOX (control (dialog, ROW_STYLE)), SEP_STYLE_DOTS);
    /* Previewed, not saved yet */
    assert_request (&panel, 25, -1);
    g_assert_cmpint (read_config ().width, ==, 10);

    gtk_dialog_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
    flush ();
    g_assert_null (find_dialog ());
    config = read_config ();
    g_assert_cmpint (config.width, ==, 25);
    g_assert_cmpint (config.style, ==, SEP_STYLE_DOTS);
    assert_request (&panel, 25, -1);
    panel_close (&panel);
}

static void
test_dialog_dismiss (gconstpointer response)
{
    GtkWidget *dialog;
    Panel panel;

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL, "[5]\nwidth=10\n");
    dialog = open_dialog (&panel);
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (control (dialog, ROW_WIDTH)), 25);
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (control (dialog, ROW_EXPAND)), TRUE);
    g_assert_cmpint (panel.last_expand, ==, TRUE);

    gtk_dialog_response (GTK_DIALOG (dialog), GPOINTER_TO_INT (response));
    flush ();
    g_assert_cmpint (panel.last_expand, ==, FALSE);
    assert_request (&panel, 10, -1);
    g_assert_cmpint (read_config ().width, ==, 10);
    panel_close (&panel);
}

/* Middle of the clock measured from the start of the panel */
static gint
clock_middle (GtkWidget *panel, GtkWidget *clock, gboolean vertical)
{
    GtkAllocation outer, inner;

    flush ();
    gtk_widget_get_allocation (panel, &outer);
    gtk_widget_get_allocation (clock, &inner);
    return vertical ? inner.y - outer.y + inner.height / 2
                    : inner.x - outer.x + inner.width / 2;
}

static void
test_center (gconstpointer data)
{
    gboolean vertical = GPOINTER_TO_INT (data);
    GtkWidget *box, *menu, *clock, *rest;
    Panel panel;
    gint along;

    /* The plugin is built once it is in the panel, like in the real one */
    box = gtk_box_new (vertical ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 0);
    menu = gtk_drawing_area_new ();
    clock = gtk_drawing_area_new ();
    rest = gtk_drawing_area_new ();
    gtk_widget_set_size_request (box, vertical ? 24 : 1000, vertical ? 1000 : 24);
    gtk_widget_set_size_request (menu, 100, 100);
    gtk_widget_set_size_request (clock, 80, 80);
    gtk_box_pack_start (GTK_BOX (box), menu, FALSE, FALSE, 0);
    gtk_box_pack_end (GTK_BOX (box), rest, TRUE, TRUE, 0);
    panel_open_in (&panel, box, vertical ? XFCE_PANEL_PLUGIN_MODE_VERTICAL : XFCE_PANEL_PLUGIN_MODE_HORIZONTAL,
                   "[5]\nwidth=10\nauto_expand=true\ncenter=true\n");
    g_assert_cmpint (panel.last_expand, !=, TRUE);
    gtk_box_pack_start (GTK_BOX (box), clock, FALSE, FALSE, 0);
    gtk_widget_show_all (panel.window);
    g_assert_cmpint (clock_middle (box, clock, vertical), ==, 500);

    /* A longer menu or a wider clock must not move it */
    for (along = 40; along <= 400; along += 120) {
        gtk_widget_set_size_request (menu, along, along);
        g_assert_cmpint (clock_middle (box, clock, vertical), ==, 500);
    }
    gtk_widget_set_size_request (clock, 120, 120);
    g_assert_cmpint (clock_middle (box, clock, vertical), ==, 500);

    /* Without room it gives up the center but not the space of the others */
    gtk_widget_set_size_request (menu, 700, 700);
    g_assert_cmpint (clock_middle (box, clock, vertical), ==, 761);
    panel_close (&panel);
}

static void
test_removed (void)
{
    gchar *path = sep_config_default_path ();
    gchar *text;
    Panel panel;

    panel_open (&panel, XFCE_PANEL_PLUGIN_MODE_HORIZONTAL, "[5]\nwidth=10\n[50]\nwidth=80\n");
    open_dialog (&panel);
    xfce_panel_plugin_provider_removed (XFCE_PANEL_PLUGIN_PROVIDER (panel.plugin));
    panel_close (&panel);

    /* The settings dialog goes away with its separator */
    g_assert_null (find_dialog ());
    g_assert_true (g_file_get_contents (path, &text, NULL, NULL));
    g_assert_null (strstr (text, "[5]"));
    g_assert_nonnull (strstr (text, "[50]"));
    g_free (text);
    g_free (path);
}

int
main (int argc, char **argv)
{
    GModule *module;

    if (g_strcmp0 (g_getenv ("GDK_BACKEND"), "broadway") != 0)
        g_error ("run this through tests/run-headless.sh");

    gtk_test_init (&argc, &argv, NULL);
    g_assert_cmpint (argc, ==, 2);

    module = g_module_open (argv[1], G_MODULE_BIND_LOCAL);
    if (module == NULL)
        g_error ("%s", g_module_error ());
    g_assert_true (g_module_symbol (module, "xfce_panel_module_construct", (gpointer *) &construct));

    g_test_add_func ("/plugin/fixed-width", test_fixed_width);
    g_test_add_func ("/plugin/narrow", test_narrow);
    g_test_add_func ("/plugin/expand", test_expand);
    g_test_add_func ("/plugin/orientation", test_orientation);
    g_test_add_func ("/plugin/styles", test_styles);
    g_test_add_func ("/plugin/length-and-opacity", test_length_and_opacity);
    g_test_add_func ("/plugin/dialog-accept", test_dialog_accept);
    g_test_add_data_func ("/plugin/dialog-cancel", GINT_TO_POINTER (GTK_RESPONSE_CANCEL),
                          test_dialog_dismiss);
    g_test_add_data_func ("/plugin/dialog-close", GINT_TO_POINTER (GTK_RESPONSE_DELETE_EVENT),
                          test_dialog_dismiss);
    g_test_add_data_func ("/plugin/center", GINT_TO_POINTER (FALSE), test_center);
    g_test_add_data_func ("/plugin/center-vertical", GINT_TO_POINTER (TRUE), test_center);
    g_test_add_func ("/plugin/removed", test_removed);

    return g_test_run ();
}
