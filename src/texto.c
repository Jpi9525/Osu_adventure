#include "texto.h"
#include <stdio.h> //para NULL

#define TAM_TITULO 36 //desde este tamano se usa Cinzel

static Font cinzel;
static Font medieval;

//Se cargan grandes y con mipmaps para que se vean bien tambien en chiquito
static Font cargar(const char *archivo)
{
    Font f = LoadFontEx(archivo, 72, NULL, 0);
    GenTextureMipmaps(&f.texture);
    SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
    return f;
}

void texto_cargar(void)
{
    cinzel = cargar("assets/fuentes/Cinzel.ttf");
    medieval = cargar("assets/fuentes/MedievalSharp.ttf");
}

void texto_descargar(void)
{
    UnloadFont(cinzel);
    UnloadFont(medieval);
}

static Font fuente(int tam)
{
    return tam >= TAM_TITULO ? cinzel : medieval;
}

void texto_dibujar(const char *texto, int x, int y, int tam, Color color)
{
    DrawTextEx(fuente(tam), texto, (Vector2){(float)x, (float)y}, (float)tam, tam / 20.0f, color);
}

int texto_medir(const char *texto, int tam)
{
    return (int)MeasureTextEx(fuente(tam), texto, (float)tam, tam / 20.0f).x;
}
