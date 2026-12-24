#include "separator-config.h"

#include <glib/gstdio.h>

#define CONF_FILE "xfce4-panel-custom-separator.conf"

static const gchar *style_names[SEP_N_STYLES] = {
    "transparent", "solid", "line", "dashed", "dots"
};

gchar *
sep_config_default_path (void)
{
    return g_build_filename (g_get_user_config_dir (), CONF_FILE, NULL);
}

void
sep_config_init (SepConfig *config)
{
    config->width = 6;
    config->auto_expand = FALSE;
    config->center = FALSE;
    config->style = SEP_STYLE_TRANSPARENT;
    config->thickness = 1;
    config->length = 100;
    config->theme_color = FALSE;
    gdk_rgba_parse (&config->color, "#800080");
    config->opacity = 100;
}

static void
group_name (gchar *buffer, gsize size, gint plugin_id)
{
    g_snprintf (buffer, size, "%d", plugin_id);
}

static void
read_int (GKeyFile *file, const gchar *group, const gchar *key,
          gint min, gint max, gint *value)
{
    GError *error = NULL;
    gint number = g_key_file_get_integer (file, group, key, &error);

    if (error == NULL)
        *value = CLAMP (number, min, max);
    else
        g_error_free (error);
}

static void
read_boolean (GKeyFile *file, const gchar *group, const gchar *key,
              gboolean *value)
{
    GError *error = NULL;
    gboolean flag = g_key_file_get_boolean (file, group, key, &error);

    if (error == NULL)
        *value = flag;
    else
        g_error_free (error);
}

static void
read_style (GKeyFile *file, const gchar *group, SepStyle *style)
{
    gchar *name = g_key_file_get_string (file, group, "style", NULL);
    gboolean transparent = TRUE;
    gint i;

    for (i = 0; name != NULL && i < SEP_N_STYLES; i++) {
        if (g_ascii_strcasecmp (g_strstrip (name), style_names[i]) == 0) {
            *style = i;
            g_free (name);
            return;
        }
    }
    g_free (name);

    /* Files written by 1.0.x only have the "transparent" flag */
    read_boolean (file, group, "transparent", &transparent);
    *style = transparent ? SEP_STYLE_TRANSPARENT : SEP_STYLE_SOLID;
}

/* Returns FALSE only for real problems, not when the file does not exist */
static gboolean
open_file (GKeyFile *file, const gchar *path, GError **error)
{
    GError *local = NULL;

    if (g_key_file_load_from_file (file, path, G_KEY_FILE_NONE, &local))
        return TRUE;

    if (g_error_matches (local, G_FILE_ERROR, G_FILE_ERROR_NOENT)) {
        g_error_free (local);
        return TRUE;
    }

    g_propagate_error (error, local);
    return FALSE;
}

gboolean
sep_config_load (SepConfig *config, const gchar *path,
                 gint plugin_id, GError **error)
{
    GKeyFile *file = g_key_file_new ();
    gchar group[16];
    gboolean ok;

    sep_config_init (config);
    group_name (group, sizeof (group), plugin_id);

    ok = open_file (file, path, error);
    if (ok && g_key_file_has_group (file, group)) {
        gchar *color = g_key_file_get_string (file, group, "color", NULL);
        GdkRGBA rgba;

        read_int (file, group, "width", SEP_WIDTH_MIN, SEP_WIDTH_MAX, &config->width);
        read_int (file, group, "thickness", SEP_THICKNESS_MIN, SEP_THICKNESS_MAX,
                  &config->thickness);
        read_int (file, group, "length", SEP_LENGTH_MIN, SEP_LENGTH_MAX, &config->length);
        read_int (file, group, "opacity", 0, 100, &config->opacity);
        read_boolean (file, group, "auto_expand", &config->auto_expand);
        read_boolean (file, group, "center", &config->center);
        read_boolean (file, group, "theme_color", &config->theme_color);
        read_style (file, group, &config->style);

        if (color != NULL && gdk_rgba_parse (&rgba, g_strstrip (color))) {
            config->color = rgba;
            config->color.alpha = 1.0;
        }
        g_free (color);
    }

    g_key_file_free (file);
    return ok;
}

static gint
channel (gdouble value)
{
    return (gint) (CLAMP (value, 0.0, 1.0) * 255 + 0.5);
}

gboolean
sep_config_save (const SepConfig *config, const gchar *path,
                 gint plugin_id, GError **error)
{
    GKeyFile *file = g_key_file_new ();
    GError *local = NULL;
    gchar group[16];
    gchar color[8];
    gchar *dir;
    gboolean ok;

    if (!open_file (file, path, &local)) {
        gchar *backup;
        gboolean renamed;

        /* Anything but a syntax error (permissions, I/O) must not end up
         * overwriting the settings of the other instances */
        if (local->domain != G_KEY_FILE_ERROR) {
            g_propagate_error (error, local);
            g_key_file_free (file);
            return FALSE;
        }

        backup = g_strconcat (path, ".bak", NULL);
        renamed = g_rename (path, backup) == 0;
        g_free (backup);
        if (!renamed) {
            g_propagate_error (error, local);
            g_key_file_free (file);
            return FALSE;
        }
        g_error_free (local);
        g_key_file_free (file);
        file = g_key_file_new ();
    }

    group_name (group, sizeof (group), plugin_id);
    g_snprintf (color, sizeof (color), "#%02x%02x%02x",
                (guint) channel (config->color.red) & 0xff,
                (guint) channel (config->color.green) & 0xff,
                (guint) channel (config->color.blue) & 0xff);

    g_key_file_set_integer (file, group, "width", config->width);
    /* Still written so that going back to 1.0.x keeps working */
    g_key_file_set_boolean (file, group, "transparent",
                            config->style == SEP_STYLE_TRANSPARENT);
    g_key_file_set_boolean (file, group, "auto_expand", config->auto_expand);
    g_key_file_set_boolean (file, group, "center", config->center);
    g_key_file_set_string (file, group, "color", color);
    g_key_file_set_string (file, group, "style", style_names[config->style]);
    g_key_file_set_integer (file, group, "thickness", config->thickness);
    g_key_file_set_integer (file, group, "length", config->length);
    g_key_file_set_integer (file, group, "opacity", config->opacity);
    g_key_file_set_boolean (file, group, "theme_color", config->theme_color);

    dir = g_path_get_dirname (path);
    g_mkdir_with_parents (dir, 0700);
    g_free (dir);

    ok = g_key_file_save_to_file (file, path, error);
    g_key_file_free (file);
    return ok;
}

gboolean
sep_config_remove (const gchar *path, gint plugin_id, GError **error)
{
    GKeyFile *file = g_key_file_new ();
    gchar group[16];
    gboolean ok;

    group_name (group, sizeof (group), plugin_id);

    ok = open_file (file, path, error);
    if (ok && g_key_file_has_group (file, group)) {
        g_key_file_remove_group (file, group, NULL);
        ok = g_key_file_save_to_file (file, path, error);
    }

    g_key_file_free (file);
    return ok;
}
