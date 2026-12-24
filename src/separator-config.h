#ifndef SEPARATOR_CONFIG_H
#define SEPARATOR_CONFIG_H

#include <gdk/gdk.h>

G_BEGIN_DECLS

#define SEP_WIDTH_MIN     1
#define SEP_WIDTH_MAX     5000
#define SEP_THICKNESS_MIN 1
#define SEP_THICKNESS_MAX 20
#define SEP_LENGTH_MIN    10
#define SEP_LENGTH_MAX    100

typedef enum {
    SEP_STYLE_TRANSPARENT,
    SEP_STYLE_SOLID,
    SEP_STYLE_LINE,
    SEP_STYLE_DASHED,
    SEP_STYLE_DOTS,
    SEP_N_STYLES
} SepStyle;

typedef struct {
    gint     width;        /* px along the panel, ignored when auto_expand */
    gboolean auto_expand;
    gboolean center;       /* place the next item in the middle of the panel */
    SepStyle style;
    gint     thickness;    /* px, for line, dashed and dots */
    gint     length;       /* % of the panel size that is painted */
    gboolean theme_color;  /* use the panel text color instead of color */
    GdkRGBA  color;        /* always opaque, see opacity */
    gint     opacity;      /* 0-100 */
} SepConfig;

gchar   *sep_config_default_path (void);
void     sep_config_init         (SepConfig *config);

/* Always leaves a usable config. A missing file or group is not an error. */
gboolean sep_config_load         (SepConfig *config, const gchar *path,
                                  gint plugin_id, GError **error);

/* Keeps the groups of the other instances. An unreadable file is first
 * renamed to <path>.bak. */
gboolean sep_config_save         (const SepConfig *config, const gchar *path,
                                  gint plugin_id, GError **error);

gboolean sep_config_remove       (const gchar *path, gint plugin_id,
                                  GError **error);

G_END_DECLS

#endif
