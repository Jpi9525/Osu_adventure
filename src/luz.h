//Luces, materiales y piezas con luz

#ifndef LUZ_H
#define LUZ_H

#include "raylib.h"

#define MAX_ANTORCHAS 8

//Como reacciona una superficie a la luz
//Se llama MaterialLuz porque raylib ya tiene un struct Material
typedef struct MaterialLuz
{
    float ambiente; //cuanto de la luz ambiente refleja (0 a 1)
    float difusa; //cuanto de la luz directa refleja (0 a 1)
    float especular; //que tan fuerte es el brillo (0 = mate)
    float brillo; //que tan chiquito es el punto de brillo
} MaterialLuz;

extern const MaterialLuz MAT_ACERO;
extern const MaterialLuz MAT_MALLA;
extern const MaterialLuz MAT_TELA;
extern const MaterialLuz MAT_CUERO;
extern const MaterialLuz MAT_PIEDRA;
extern const MaterialLuz MAT_PASTO;
extern const MaterialLuz MAT_MASCARA;

//Configuracion de las luces
void luz_poner_ambiente(float ambiente);
void luz_poner_sol(Vector3 direccion, Color color, float intensidad);
void luz_quitar_antorchas(void); //al entrar a un nivel se quitan las del anterior
void luz_agregar_antorcha(Vector3 pos, Color color, float intensidad, float alcance);
void luz_parpadear_antorchas(float t); //se llama cada frame con el tiempo
void luz_poner_camara(Vector3 hacia_camara); //direccion hacia la camara (para el brillo)
void luz_guardar(void); //la cinematica cambia las luces: antes de empezar se guardan
void luz_restaurar(void); //y al terminar se regresan como estaban

//El retrato del combate tiene su propia camara y su propia luz
void luz_empezar_retrato(void);
void luz_terminar_retrato(void);

//Color con luz de un punto (p y n en coordenadas de la pieza)
Color luz_local(Vector3 p, Vector3 n, MaterialLuz m, Color base);

//Piezas con textura y luz
void luz_caja(Vector3 centro, Vector3 tam, Texture2D tex, Color color, MaterialLuz m);
void luz_caja_baldosa(Vector3 centro, Vector3 tam, Texture2D tex, Color color, MaterialLuz m, float baldosa); //baldosas mas grandes = mas rapido
void luz_esfera(Vector3 centro, Vector3 radio, Texture2D tex, Color color, MaterialLuz m);
void luz_cilindro(Vector3 base, float radio_abajo, float radio_arriba, float alto, Texture2D tex, Color color, MaterialLuz m); //radio_arriba 0 = cono

//Texturas procedurales
float ruido(int x, int y); //numero "al azar" entre 0 y 1, siempre el mismo para el mismo pixel
Color multiplicar_color(Color c, float k);
Texture2D generar_textura(int tam, Color (*pixel)(int i, int j));

#endif
