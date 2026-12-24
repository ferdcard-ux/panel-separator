#include <string.h>

#include <glib/gstdio.h>

#include "separator-config.h"

typedef struct {
    gchar *dir;
    gchar *path;
} Fixture;

static void
setup (Fixture *f, gconstpointer data)
{
    f->dir = g_dir_make_tmp ("separator-XXXXXX", NULL);
    f->path = g_build_filename (f->dir, "separator.conf", NULL);
}

static void
teardown (Fixture *f, gconstpointer data)
{
    gchar *backup = g_strconcat (f->path, ".bak", NULL);

    g_remove (f->path);
    g_remove (backup);
    g_assert_cmpint (g_rmdir (f->dir), ==, 0);
    g_free (backup);
    g_free (f->path);
    g_free (f->dir);
}

static void
write_file (Fixture *f, const gchar *text)
{
    g_assert_true (g_file_set_contents (f->path, text, -1, NULL));
}

static void
load (Fixture *f, gint id, SepConfig *config)
{
    GError *error = NULL;

    g_assert_true (sep_config_load (config, f->path, id, &error));
    g_assert_no_error (error);
}

static void
save (Fixture *f, gint id, const SepConfig *config)
{
    GError *error = NULL;

    g_assert_true (sep_config_save (config, f->path, id, &error));
    g_assert_no_error (error);
}

static void
assert_defaults (const SepConfig *config)
{
    g_assert_cmpint (config->width, ==, 6);
    g_assert_false (config->auto_expand);
    g_assert_false (config->center);
    g_assert_cmpint (config->style, ==, SEP_STYLE_TRANSPARENT);
    g_assert_cmpint (config->thickness, ==, 1);
    g_assert_cmpint (config->length, ==, 100);
    g_assert_cmpint (config->opacity, ==, 100);
    g_assert_false (config->theme_color);
}

static void
test_missing_file (Fixture *f, gconstpointer data)
{
    SepConfig config;

    load (f, 4, &config);
    assert_defaults (&config);
    g_assert_false (g_file_test (f->path, G_FILE_TEST_EXISTS));
}

static void
test_legacy_file (Fixture *f, gconstpointer data)
{
    SepConfig config;

    write_file (f, "[4]\nwidth=620\ntransparent=true\nauto_expand=false\ncolor=#800080\n"
                   "[2]\nwidth=390\ntransparent=false\nauto_expand=true\ncolor=#ff0000\n\n\n\n");

    load (f, 4, &config);
    g_assert_cmpint (config.width, ==, 620);
    g_assert_false (config.auto_expand);
    g_assert_cmpint (config.style, ==, SEP_STYLE_TRANSPARENT);

    load (f, 2, &config);
    g_assert_cmpint (config.width, ==, 390);
    g_assert_true (config.auto_expand);
    g_assert_cmpint (config.style, ==, SEP_STYLE_SOLID);
    g_assert_cmpfloat (config.color.red, ==, 1.0);
    g_assert_cmpint (config.opacity, ==, 100);

    load (f, 40, &config);
    assert_defaults (&config);
}

static void
test_round_trip (Fixture *f, gconstpointer data)
{
    SepConfig in, out;
    gint style;

    for (style = 0; style < SEP_N_STYLES; style++) {
        sep_config_init (&in);
        in.width = 33;
        in.auto_expand = TRUE;
        in.center = TRUE;
        in.style = style;
        in.thickness = 4;
        in.length = 60;
        in.opacity = 45;
        in.theme_color = TRUE;
        gdk_rgba_parse (&in.color, "#1d80fe");
        save (f, 7, &in);

        load (f, 7, &out);
        g_assert_cmpint (out.width, ==, 33);
        g_assert_true (out.auto_expand);
        g_assert_true (out.center);
        g_assert_cmpint (out.style, ==, style);
        g_assert_cmpint (out.thickness, ==, 4);
        g_assert_cmpint (out.length, ==, 60);
        g_assert_cmpint (out.opacity, ==, 45);
        g_assert_true (out.theme_color);
        g_assert_true (gdk_rgba_equal (&in.color, &out.color));
    }
}

static void
test_bad_values (Fixture *f, gconstpointer data)
{
    SepConfig config;

    write_file (f, "[1]\nwidth=99999\nthickness=0\nlength=-5\nopacity=200\n"
                   "auto_expand=maybe\nstyle=zigzag\ncolor=nope\n[3]\nwidth=abc\n");

    load (f, 1, &config);
    g_assert_cmpint (config.width, ==, SEP_WIDTH_MAX);
    g_assert_cmpint (config.thickness, ==, SEP_THICKNESS_MIN);
    g_assert_cmpint (config.length, ==, SEP_LENGTH_MIN);
    g_assert_cmpint (config.opacity, ==, 100);
    g_assert_false (config.auto_expand);
    g_assert_cmpint (config.style, ==, SEP_STYLE_TRANSPARENT);
    g_assert_cmpfloat (config.color.alpha, ==, 1.0);

    load (f, 3, &config);
    assert_defaults (&config);
}

/* 1.0.x added blank lines every time */
static void
test_save_does_not_grow (Fixture *f, gconstpointer data)
{
    SepConfig config;
    gchar *first, *last;
    gint i;

    write_file (f, "[2]\nwidth=10\n\n\n[4]\nwidth=20\n\n\n\n");
    load (f, 2, &config);
    save (f, 2, &config);
    g_assert_true (g_file_get_contents (f->path, &first, NULL, NULL));
    for (i = 0; i < 5; i++)
        save (f, 2, &config);
    g_assert_true (g_file_get_contents (f->path, &last, NULL, NULL));

    g_assert_cmpstr (first, ==, last);
    g_assert_null (strstr (last, "\n\n\n"));
    g_free (first);
    g_free (last);

    load (f, 4, &config);
    g_assert_cmpint (config.width, ==, 20);
}

static void
test_remove (Fixture *f, gconstpointer data)
{
    SepConfig config;

    g_assert_true (sep_config_remove (f->path, 2, NULL));
    g_assert_false (g_file_test (f->path, G_FILE_TEST_EXISTS));

    write_file (f, "[2]\nwidth=10\n[20]\nwidth=200\n");
    g_assert_true (sep_config_remove (f->path, 2, NULL));

    load (f, 2, &config);
    assert_defaults (&config);
    load (f, 20, &config);
    g_assert_cmpint (config.width, ==, 200);
}

static void
test_corrupt_file (Fixture *f, gconstpointer data)
{
    const gchar *garbage = "[2]\nwidth=10\nthis is not a setting\n";
    gchar *backup = g_strconcat (f->path, ".bak", NULL);
    gchar *text;
    SepConfig config;
    GError *error = NULL;

    write_file (f, garbage);
    g_assert_false (sep_config_load (&config, f->path, 2, &error));
    g_assert_nonnull (error);
    g_clear_error (&error);
    assert_defaults (&config);

    config.width = 50;
    save (f, 2, &config);
    load (f, 2, &config);
    g_assert_cmpint (config.width, ==, 50);

    g_assert_true (g_file_get_contents (backup, &text, NULL, NULL));
    g_assert_cmpstr (text, ==, garbage);
    g_free (text);
    g_free (backup);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);

#define ADD(name, func) g_test_add ("/config/" name, Fixture, NULL, setup, func, teardown)
    ADD ("missing-file", test_missing_file);
    ADD ("legacy-file", test_legacy_file);
    ADD ("round-trip", test_round_trip);
    ADD ("bad-values", test_bad_values);
    ADD ("save-does-not-grow", test_save_does_not_grow);
    ADD ("remove", test_remove);
    ADD ("corrupt-file", test_corrupt_file);

    return g_test_run ();
}
