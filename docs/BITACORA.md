# BITÁCORA DE DESARROLLO — xfce4-custom-separator

Historial completo del desarrollo del plugin separador configurable para XFCE Panel.

**Repositorio:** https://github.com/ferdcard-ux/panel-separator
**Autor:** ferdcard
**Inicio:** 14 de julio de 2026
**Licencia:** GPL-2.0

---

## Resumen del proyecto

Plugin externo para XFCE Panel 4.18+ que permite insertar separadores visuales con ancho, color, transparencia y modo auto-expand configurables. Soporta múltiples instancias independientes con configuración persistente.

**Stack:** C, GTK 3, GKeyFile, libxfce4panel-2.0, Makefile, empaquetado Debian.

**Estado actual:** v1.2.1 — con tests y empaquetado como `.deb`.

---

## Registro de cambios

### 2026-07-14 — v1.0.0 (commit `bd5e608`)

**Lanzamiento inicial del plugin.**

Se creó el proyecto completo en una sola sesión:

**Funcionalidades implementadas:**
- Plugin externo registrado con `XFCE_PANEL_PLUGIN_REGISTER(construct)`
- `SeparatorData` struct para estado de cada instancia (ancho, color, transparencia)
- Ancho configurable de 1 a 5000 píxeles con `GtkSpinButton`
- Selector de color RGB con `GtkColorButton`
- Modo transparente / visible (toggle checkbox)
- Dibujado del separador con Cairo (`cairo_paint` sobre `GtkDrawingArea`)
- Diálogo de configuración accesible desde clic derecho del panel (`configure-plugin` signal)
- Configuración persistente en formato INI: `~/.config/xfce4-panel-custom-separator.conf`
- Parser de config escrito a mano (sin dependencias externas)
- Handler de `size-changed` para re-aplicar ancho al cambiar tamaño del panel

**Empaquetado Debian:**
- `debian/control` con dependencias de build
- `debian/rules` con overrides para GCC directo
- `debian/custom-separator.desktop` descriptor del plugin (API 2.0, wrapper-2.0 externo)
- `debian/postinst` que detecta usuario real, lee `xfce4-panel.xml`, y añade el plugin automáticamente
- `debian/postrm` que elimina la entrada del plugin al desinstalar
- `debian/install` mapeo de archivos
- `make deb` para generar paquete en `output/`

**Archivos creados (11):**
`separator-plugin.c` (210 líneas), `Makefile`, `README.md`, `.gitignore`, y 7 archivos en `debian/`.

---

### 2026-07-15 — v1.0.0+ (commit `8da0ba6`)

**Multi-instance, auto-expand y limpieza.**

Se refactorizó el plugin para soportar múltiples instancias independientes:

**Cambios en `separator-plugin.c` (210 → 354 líneas, +174 netas):**
- Nueva función `read_plugin_id_from_cmdline()`: lee `/proc/self/cmdline` para obtener el plugin ID asignado por el panel
- `load_config()` reescrito: parsea secciones `[plugin-ID]` del archivo INI en vez de leer todo globalmente
- `save_config()` reescrito: reemplaza o agrega la sección correspondiente manteniendo las demás intactas
- Nuevo campo `auto_expand` en `SeparatorData`
- Nueva función `apply_expand_mode()`: alterna entre `hexpand=TRUE` (llena espacio) y ancho fijo
- Nuevo callback `on_expand_toggled()`: desactiva el spin de ancho cuando auto-expand está activo
- Callback `on_color_toggled()` para desactivar botón de color en modo transparente
- Refactor del diálogo `on_configure()`: layout con `GtkGrid`, checkboxes reordenados
- Configuración por instancia: cada separador guarda `[2]`, `[4]`, etc. independientemente

**Cambios en `README.md`:**
- Documentación actualizada con nuevas funciones (auto-expand, multi-instance)
- Ejemplo de config INI con múltiples secciones

**Limpieza:**
- Eliminados artefactos de build que se habían commiteado por error

---

### 2026-07-18 — Bugfix: crash intermitente al iniciar sesión

**Problema:** Algunas veces al hacer login, el separador no cargaba y XFCE mostraba "el complemento se ha detenido forzosamente".

**Causa raíz:** Buffer overread en `read_plugin_id_from_cmdline()`. Al parsear `/proc/self/cmdline`, cuando se procesaba el último argumento, `p += strlen(p) + 1` apuntaba más allá del buffer asignado por `g_file_get_contents`. La llamada a `strlen(p)` sobre ese puntero era undefined behavior — dependiendo del estado de la memoria, podía funcionar o crashear con segfault.

**Fix (2 cambios en `separator-plugin.c`):**
1. `read_plugin_id_from_cmdline()`: se usa `gsize length` y un puntero `end = cmdline + length` para limitar el ciclo. La condición ahora es `while (p < end)` en vez de `while (strlen(p) > 0)`, evitando el acceso fuera de rango.
2. `construct()`: se agregó un fallback — si `read_plugin_id_from_cmdline()` retorna -1, intenta obtener el ID via `g_object_get_data(G_OBJECT(plugin), "xfce-plugin-id")` antes de continuar. Si ambos fallan, el plugin carga con defaults en vez de crashear.

### 2026-12-24 — v1.1.0

**Corrección de fallos, tests, nuevos estilos y reorganización del repositorio.**

**Fallos corregidos:**
- **Auto-expand de 1 píxel.** `hexpand` solo afecta al widget dentro del proceso del plugin; el espacio lo reparte el panel. Hicieron falta tres cambios: pedir la expansión con `xfce_panel_plugin_set_expand()`; pedir 8 px, porque el panel reparte en proporción a lo que pide cada elemento; y pasar a plugin interno, porque el panel 4.20 en X11 centra los externos sin estirarlos (`gtk_box_pack_start` con `fill = FALSE`).
- **`postinst` y `postrm` editaban `xfce4-panel.xml` con `sed`.** En una simulación, desinstalar borraba también `configver`, solo quitaba un separador y, con un `plugin-21`, rompía el XML. Se eliminaron ambos scripts: el usuario añade y quita el plugin desde el panel.
- El diálogo guardaba al cerrarse con la X.
- Cada guardado añadía líneas vacías al archivo.
- El ID se leía de `/proc/self/cmdline`; ahora se usa `xfce_panel_plugin_get_unique_id()`.
- Los colores se truncaban al guardarse; ahora se redondean.

**Mejoras:** estilos línea, discontinua y puntos; grosor, longitud, opacidad y color del tema; paneles verticales; vista previa; traducción al español; limpieza de ajustes al quitar un separador.

**Tests:** `tests/test-config.c` cubre la configuración y `tests/test-plugin.c` carga el `.so` como lo hace el panel, en un servidor Broadway sin pantalla.

**Repositorio:** código en `src/`, descriptor en `data/`, documentación en `docs/`, paquetes en `output/`. Se restauraron los permisos 644.

---

## Arquitectura y diseño

### Módulos

- `src/separator-config.c`: lee, valida y escribe los ajustes. No depende del panel.
- `src/separator-plugin.c`: widget, dibujado, diálogo y señales del panel.

### Flujo de vida del plugin

```
construct()
  ├── xfce_panel_plugin_get_unique_id() → ID de la instancia
  ├── sep_config_load() → sección [ID] del archivo
  ├── gtk_drawing_area_new() → widget de dibujo
  ├── Señales: size-changed, mode-changed, configure-plugin, about, removed, free-data
  └── apply_config() → tamaño y expansión
```

### Sistema de configuración

- **Ruta:** `~/.config/xfce4-panel-custom-separator.conf` (respeta `XDG_CONFIG_HOME`)
- **Clave:** sección `[ID]` por instancia; guardar una conserva las demás
- **Valores inválidos:** se limitan al rango o se usa el predeterminado
- **Archivo ilegible:** se carga con valores predeterminados y, al guardar, el original pasa a `.bak`

### Dibujado

`on_draw()` pinta siempre como en un panel horizontal. En uno vertical intercambia los ejes con una matriz de Cairo.

---

## Dependencias

### Runtime
- XFCE Panel 4.18+
- libxfce4panel-2.0
- libxfce4util
- GTK 3

### Build
- gcc
- make
- pkg-config
- gettext
- debhelper-compat (= 13)
- broadwayd (`libgtk-3-bin`), solo para `make check-plugin`

---

### 2026-12-24 — v1.2.0 y v1.2.1

**Opción para centrar el elemento siguiente.** El separador recalcula su ancho cada vez que el panel reparte el espacio, así que el reloj no se mueve aunque cambie lo que tiene delante.

- **1.2.0:** añade la opción y corrige el mínimo de los separadores, que ocupaban al menos un cuadrado del alto del panel.
- **1.2.1:** la opción no actuaba en un panel real. El panel construye el plugin cuando ya está colocado, y la señal `parent-set` no llegaba. El test ahora lo monta en ese mismo orden.

## Decisiones de diseño

| Decisión | Alternativa descartada | Razón |
|---|---|---|
| GKeyFile (GLib) | Parser INI a mano (1.0.x) | Ya viene con GTK, valida y escribe de forma atómica |
| ID vía `xfce_panel_plugin_get_unique_id()` | `/proc/self/cmdline` (1.0.x) | API estable; el método anterior causó un crash |
| Plugin interno (`X-XFCE-Internal=true`) | Externo con wrapper-2.0 (1.0.x) | El panel no estira los externos, y evita un proceso por separador. A cambio, un crash del plugin afectaría al panel |
| Config en `~/.config/` | xfconf (xfce settings daemon) | Más simple, sin daemon, archivo directo |
| GtkGrid layout en diálogo | GtkTable (deprecated), manual packing | Layout moderno y limpio para GTK 3 |

---

## Pendiente / Ideas futuras

- [ ] Borde/outline configurable
- [ ] Icono personalizado en el panel
- [ ] Probar en Wayland
- [ ] Publicación en repositorio PPA

---

## Comandos

Ver la sección «Desarrollo» del [README](../README.md).
