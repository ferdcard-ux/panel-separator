# xfce4-custom-separator v1.2.1

## Novedades

- **Centrar en el panel el elemento siguiente.** Con esta opción en el separador que va antes del reloj, este queda siempre en el centro, sin importar lo que ocupen los elementos anteriores.

## Correcciones

- Un separador puede ser más estrecho que el alto del panel. Antes ocupaba al menos un cuadrado.

## Instalación

```bash
sudo apt install ./xfce4-custom-separator_1.2.1_amd64.deb
xfce4-panel -r
```

---

# xfce4-custom-separator v1.1.0

## Correcciones

- **El auto-expand funciona.** Antes el separador quedaba con 1 píxel de ancho. Ahora el plugin se carga dentro del panel, como el separador estándar, y ya no usa un proceso por separador.
- **Instalar y desinstalar ya no edita el XML del panel.** La versión anterior podía borrar ajustes ajenos o dejar el archivo ilegible.
- Cerrar el diálogo con la X descarta los cambios en vez de guardarlos.
- El archivo de configuración ya no acumula líneas vacías.
- Los ajustes de un separador se borran al quitarlo del panel.
- El ID se obtiene con la API del panel, sin leer `/proc/self/cmdline`.

## Novedades

- Estilos línea, línea discontinua y puntos, con grosor y longitud ajustables.
- Opacidad y opción de usar el color del texto del panel.
- Paneles verticales y de tipo barra de escritorio.
- Vista previa en el panel mientras se edita.
- Traducción al español y ventana «Acerca de».

## Instalación

```bash
sudo apt install ./xfce4-custom-separator_1.1.0_amd64.deb
xfce4-panel -r
```

La configuración de 1.0.x se conserva. El plugin ya no se añade solo al panel: usa **Añadir elementos nuevos**.

---

# xfce4-custom-separator v1.0.1

## Bugfix

- **Crash intermitente al iniciar sesión.** Corregido buffer overread en `read_plugin_id_from_cmdline()` que causaba segfault dependiendo del layout de memoria del sistema. El plugin ahora parsea `/proc/self/cmdline` con bounds checking correcto y tiene un fallback para obtener el plugin ID si la lectura del cmdline falla.

## Instalación

```bash
sudo dpkg -i xfce4-custom-separator_1.0.1_amd64.deb
```

## Cambios desde v1.0.0

- `separator-plugin.c:34-60` — read_plugin_id_from_cmdline() reescrita con `p < end` en vez de `strlen(p) > 0`
- `separator-plugin.c:334-337` — fallback para plugin ID via `xfce-plugin-id` property
- `debian/changelog` — versión 1.0.1
