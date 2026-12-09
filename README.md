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

## Archivos del codigo

| Archivo | Que hace |
| --- | --- |
| `main.c` | Abre la ventana, carga todo y corre el ciclo: cada frame actualiza y dibuja el estado que esta arriba de la pila |
| `juego.h` | Lo que comparten los archivos: constantes, estructuras, variables compartidas (`extern`) y las funciones de cada uno |
| `pila_estados.c` | La pila de estados (menu, mapa, combate, pausa...) |
| `exploracion.c` | El mapa: el heroe caminando, choques, objetos, el castillo en 3D y el HUD |
| `combate.c` | El combate de la historia: musica, espadazo, ataques del enemigo, retratos, ganar y perder |
| `ritmo.c` | Notas, calificar (perfecto, bien, fallo), puntaje y precision. Lo usan el combate y el modo libre |
| `pantallas.c` | Tutorial, resultado, pausa, menu y la pantalla del nombre (cuenta o invitado) |
| `libre.c` | Modo libre: la lista de canciones, la cancion en toda la pantalla y su resultado |
| `cinematica.c` | Las cinematicas tipo comic (render a textura) |
| `nivel.c` | Lee los niveles de `.txt` en una lista ligada |
| `partitura.c` | Lee las partituras de `.txt` en un arreglo de notas |
| `luz.c` | Iluminacion (sol, antorchas, Blinn-Phong) y piezas con luz |
| `caballero.c` | El caballero jerarquico del mapa |
| `rostro.c` | Las caras como grafo (mascara del heroe y cara del brujo) |
| `partida.c` | El JSON de cada partida |
| `cuenta.c` | Entrar con cuenta y subir la partida con el puente de Python |
| `texto.c` | Las fuentes Cinzel y MedievalSharp |

## Jugar con tu cuenta

Si dejas la contrasena vacia juegas como invitado y la partida solo se guarda en `partidas/`.
Para entrar con tu cuenta (la de la pagina de la rama `bda`), el juego usa el puente `scripts/puente.py` de esa rama:

1. Copia `puente.ejemplo.txt` como `puente.txt` y pon la ruta de tu carpeta de la rama `bda`.
2. MongoDB tiene que estar prendido.
3. Al terminar la partida, el puente la sube a tu cuenta. Si no se puede, el JSON se queda en `partidas/` y lo subes despues desde la pagina.

## Modo libre

Un osu con los mapas que suben los creadores en la pagina (rama `bda`):

1. En la pagina: Mapas -> Preparar descarga -> Descargar .zip.
2. Descomprime el zip dentro de la carpeta `canciones/` del juego (el zip ya trae su carpeta con `mapa.txt` y `cancion.ogg`).
3. En el juego: Modo libre, tu usuario, eliges la cancion con las flechas y Enter. Si la carpeta cambia, F5 la vuelve a leer.

Clic, Z o X sobre cada nota cuando el anillo llega al borde. Fallar quita vida; con cuenta, la partida se sube al ranking del mapa.

## Controles

| Tecla | Accion          |
| ----- | --------------- |
| W A S D | Moverse       |
| ESC   | Salir           |

## Creditos

- Fuentes: [Cinzel](https://fonts.google.com/specimen/Cinzel) (titulos) y [MedievalSharp](https://fonts.google.com/specimen/MedievalSharp) (texto), con licencia SIL Open Font License. Sus licencias estan en `assets/fuentes/`.
- Musica: generada con `tools/generar_canciones.py` a partir de melodias de dominio publico (Beethoven, Grieg y Bach).
