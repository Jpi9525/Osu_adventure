# La Mascara de la Mala Suerte

Proyecto final de Graficacion por Computadora. Videojuego 3D en C con raylib.

Un heroe hechizado por un brujo lleva una mascara que no se puede quitar y que
le trae mala suerte. Para romper el hechizo debe llegar al castillo del brujo,
resolver los puzzles de cada zona, vencer a sus guardias en combates de ritmo
y enfrentarlo a el.

## Estructura del repositorio

| Carpeta     | Contenido                                   |
| ----------- | ------------------------------------------- |
| `src/`      | Codigo fuente (.c, .h)                      |
| `assets/`   | Texturas, modelos y shaders                 |
| `doc/`      | Documento final en PDF, diagramas y bitacora|
| `build/`    | Scripts de compilacion                      |

## Dependencias

- [raylib 6.0](https://www.raylib.com/)
- Un compilador de C (gcc)

## Clonar

```
git clone <URL-del-repositorio>
cd <carpeta-del-repositorio>
```

## Compilar y ejecutar

**Windows** (con el instalador de raylib, que queda en `C:\raylib`):

```
build\build.bat
```

**macOS / Linux** (con raylib instalado, por ejemplo `brew install raylib`):

```
sh build/build.sh
```

## Controles

| Tecla | Accion          |
| ----- | --------------- |
| W A S D | Moverse       |
| ESC   | Salir           |
