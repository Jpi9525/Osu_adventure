#include "ritmo.h"
#include "texto.h"
#include <math.h>
#include <stdio.h> //para NULL

#define COLOR_NOTA (Color){150, 90, 200, 255}

void ritmo_iniciar(Ritmo *r, const Partitura *p, float radio, Rectangle destino)
{
    r->partitura = p;
    r->tiempo = 0.0f;
    r->nota_actual = 0;
    r->perfectos = r->buenos = r->fallos = 0;
    r->combo = r->max_combo = 0;
    r->radio = radio;
    r->destino = destino;
    r->juicio_texto = NULL;
}

float ritmo_tiempo_nota(const Ritmo *r, int n)
{
    return r->partitura->desfase + r->partitura->notas[n].beat * (60.0f / r->partitura->bpm);
}

//Regla de tres del AREA_MAPA al destino
Vector2 ritmo_posicion(const Ritmo *r, int n)
{
    Vector2 p = r->partitura->notas[n].pos;
    Rectangle a = AREA_MAPA;
    return (Vector2){r->destino.x + (p.x - a.x) / a.width * r->destino.width,
                     r->destino.y + (p.y - a.y) / a.height * r->destino.height};
}

float ritmo_ultima(const Ritmo *r)
{
    if (r->partitura->num_notas == 0) return 0.0f;
    return ritmo_tiempo_nota(r, r->partitura->num_notas - 1);
}

//Cuenta la nota actual y pasa a la siguiente
static void calificar(Ritmo *r, int tipo)
{
    if (tipo == 0)
    {
        r->perfectos++;
        r->combo++;
        r->juicio_texto = "PERFECTO";
        r->juicio_color = SKYBLUE;
    }
    else if (tipo == 1)
    {
        r->buenos++;
        r->combo++;
        r->juicio_texto = "BIEN";
        r->juicio_color = GREEN;
    }
    else
    {
        r->fallos++;
        r->combo = 0;
        r->juicio_texto = "FALLO";
        r->juicio_color = RED;
    }
    if (r->combo > r->max_combo) r->max_combo = r->combo;
    r->juicio_pos = ritmo_posicion(r, r->nota_actual);
    r->juicio_inicio = r->tiempo;
    r->nota_actual++;
}

//Clic (o Z / X) encima de la siguiente nota: se califica segun que tan lejos del golpe fue
int ritmo_clic(Ritmo *r)
{
    int pico = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_X);
    if (!pico || r->nota_actual >= r->partitura->num_notas) return -1;

    float falta = ritmo_tiempo_nota(r, r->nota_actual) - r->tiempo;
    if (falta > TIEMPO_APARICION) return -1;
    if (!CheckCollisionPointCircle(GetMousePosition(), ritmo_posicion(r, r->nota_actual), r->radio)) return -1;

    float error = fabsf(falta);
    int tipo = 2;
    if (error <= VENTANA_PERFECTO) tipo = 0;
    else if (error <= VENTANA_BIEN) tipo = 1;
    calificar(r, tipo);
    return tipo;
}

int ritmo_perdida(Ritmo *r)
{
    if (r->nota_actual >= r->partitura->num_notas) return 0;
    if (r->tiempo <= ritmo_tiempo_nota(r, r->nota_actual) + VENTANA_BIEN) return 0;
    calificar(r, 2);
    return 1;
}

int ritmo_puntaje(const Ritmo *r)
{
    return r->perfectos * 300 + r->buenos * 100;
}

float ritmo_precision(const Ritmo *r)
{
    int total = r->perfectos + r->buenos + r->fallos;
    if (total == 0) return 0.0f;
    return ritmo_puntaje(r) * 100.0f / (total * 300.0f);
}

const char *ritmo_calificacion(float precision)
{
    if (precision >= 95.0f) return "S";
    if (precision >= 90.0f) return "A";
    if (precision >= 80.0f) return "B";
    if (precision >= 70.0f) return "C";
    return "D";
}

//Una nota: el circulo aparece poco a poco y el anillo se cierra hasta su borde justo en el golpe
static void dibujar_nota(const Ritmo *r, int n)
{
    float falta = ritmo_tiempo_nota(r, n) - r->tiempo;
    float progreso = fminf(1.0f - falta / TIEMPO_APARICION, 1.0f);
    float radio_anillo = r->radio * 3.0f - r->radio * 2.0f * progreso;
    Vector2 p = ritmo_posicion(r, n);
    Color c = (n == r->nota_actual) ? PINK : COLOR_NOTA;
    DrawCircleV(p, r->radio, Fade(c, progreso));
    DrawCircleLinesV(p, r->radio, Fade(RAYWHITE, progreso));
    DrawRing(p, radio_anillo - 3, radio_anillo, 0, 360, 40, Fade(RAYWHITE, progreso));
    const char *numero = TextFormat("%d", n % 9 + 1);
    texto_dibujar(numero, (int)p.x - texto_medir(numero, 40) / 2, (int)p.y - 20, 40, Fade(RAYWHITE, progreso));
}

void ritmo_dibujar(const Ritmo *r)
{
    //Las que ya aparecieron: una linea hacia la que sigue y se dibujan de atras para adelante
    int ultima = r->nota_actual;
    while (ultima + 1 < r->partitura->num_notas && ritmo_tiempo_nota(r, ultima + 1) - r->tiempo <= TIEMPO_APARICION) ultima++;
    if (r->nota_actual < r->partitura->num_notas && ritmo_tiempo_nota(r, r->nota_actual) - r->tiempo <= TIEMPO_APARICION)
    {
        for (int n = r->nota_actual; n < ultima; n++) DrawLineEx(ritmo_posicion(r, n), ritmo_posicion(r, n + 1), 3, Fade(COLOR_NOTA, 0.4f));
        for (int n = ultima; n >= r->nota_actual; n--) dibujar_nota(r, n);
    }

    //PERFECTO / BIEN / FALLO sube y se desvanece
    float t = (r->tiempo - r->juicio_inicio) / DURACION_JUICIO;
    if (r->juicio_texto != NULL && t <= 1.0f)
    {
        int x = (int)r->juicio_pos.x - texto_medir(r->juicio_texto, 30) / 2;
        texto_dibujar(r->juicio_texto, x, (int)(r->juicio_pos.y - r->radio - 30 - t * 30), 30, Fade(r->juicio_color, 1.0f - t));
    }
}
