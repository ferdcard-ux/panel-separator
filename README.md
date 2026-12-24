# xfce4-custom-separator

> **Este proyecto continúa en [xfce4-topbar](https://github.com/ferdcard-ux/xfce4-topbar)**, que reúne el menú global y el separador en un solo paquete. Este repositorio queda archivado.

Plugin separador configurable para el panel XFCE.

Permite insertar separadores con ancho, estilo, color y opacidad propios desde el clic derecho del panel. Cada separador guarda sus ajustes por separado.

## Características

- **Expandir:** el separador llena el espacio libre y empuja los demás elementos
- **Centrar:** calcula su ancho para que el elemento siguiente, por ejemplo el reloj, quede en el centro del panel
- **Ancho fijo** de 1 a 5000 píxeles
- **Estilos:** transparente, sólido, línea, línea discontinua y puntos
- **Grosor, longitud y opacidad** ajustables
- **Color** propio o el del texto del panel, que sigue al tema
- **Vista previa** en el panel mientras se edita; Cancelar o cerrar la ventana descarta los cambios
- Paneles horizontales, verticales y de tipo barra de escritorio
- Interfaz en inglés y español

## Instalación

Descarga el `.deb` de [Releases](https://github.com/ferdcard-ux/panel-separator/releases) o genéralo con `make deb`, y después:

```bash
sudo apt install ./output/xfce4-custom-separator_1.2.1_amd64.deb
xfce4-panel -r
```

Para añadir un separador: clic derecho en el panel → **Panel → Añadir elementos nuevos → Separador personalizado**. La instalación no modifica el panel por su cuenta.

## Uso

Clic derecho sobre el separador → **Propiedades**.

Los ajustes se guardan en `~/.config/xfce4-panel-custom-separator.conf`, con una sección por separador (su ID en el panel):

```ini
[4]
width=20
transparent=false
auto_expand=false
center=false
color=#800080
style=line
thickness=1
length=60
opacity=80
theme_color=false
```

| Clave | Valores |
|---|---|
| `width` | 1 a 5000 px; se ignora con `auto_expand` y con `center` |
| `auto_expand` | `true` / `false`; se ignora con `center` |
| `center` | `true` / `false` |
| `style` | `transparent`, `solid`, `line`, `dashed`, `dots` |
| `thickness` | 1 a 20 px, para `line`, `dashed` y `dots` |
| `length` | 10 a 100 % del grosor del panel |
| `color` | `#rrggbb` |
| `theme_color` | `true` usa el color del texto del panel |
| `opacity` | 0 a 100 % |
| `transparent` | Solo por compatibilidad con 1.0.x; manda `style` |

Los archivos de la versión 1.0.x se leen sin cambios. Al quitar un separador del panel se borra su sección.

## Desinstalar

Quita antes los separadores del panel y luego:

```bash
sudo apt remove xfce4-custom-separator
```

## Desarrollo

Dependencias en Ubuntu/Zorin (XFCE 4.18+):

```bash
sudo apt install build-essential debhelper gettext pkgconf libgtk-3-dev libxfce4panel-2.0-dev libxfce4util-dev libgtk-3-bin
```

| Orden | Qué hace |
|---|---|
| `make` | Compila en `build/` |
| `make check` | Ejecuta todos los tests |
| `make check-config` | Tests de la configuración, sin entorno gráfico |
| `make check-plugin` | Tests del plugin en un servidor gráfico sin pantalla (`broadwayd`) |
| `make deb` | Genera el paquete en `output/` |
| `make update-po` | Actualiza las traducciones tras cambiar un texto |
| `sudo make install` | Instala sin paquete |

Los tests no tocan tu escritorio ni tu configuración.

```
panel-separator/
├── src/        Código del plugin y de la configuración
├── data/       Descriptor .desktop del plugin
├── po/         Traducciones
├── tests/      Tests
├── debian/     Empaquetado
├── docs/       Bitácora, notas de versión, términos y copyright
├── build/      Compilación (no se versiona)
└── output/     Paquetes generados (no se versiona)
```

## Licencia

GPL-2.0. Ver [LICENSE](LICENSE).
