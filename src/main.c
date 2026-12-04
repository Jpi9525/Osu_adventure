
//Librerias
#include "raylib.h"
#include <math.h>   

//Constantes de la ventana
#define ANCHO_VENTANA 1280
#define ALTO_VENTANA 720

//Constantes del juego
#define TAM_MAPA 20.0f  
#define NUM_PAREDES 4


// Estructuras
typedef struct Heroe
{
    Vector3 pos; //posicion del centro del heroe
    float tam; //lado del cubo
    float velocidad; //unidades por segundo
} Heroe;

typedef struct Pared
{
    Vector3 centro;     // centro de la caja
    Vector3 tam;        // ancho (x), alto (y), largo (z)
    Color color;
} Pared;


//Colisiones del heroe con las paredes

//Caja de colision alineada a los ejes (AABB): esquina minima y maxima
BoundingBox caja_de(Vector3 centro, Vector3 tam)
{
    BoundingBox caja;
    caja.min = (Vector3){centro.x - tam.x/2, centro.y - tam.y/2, centro.z - tam.z/2};
    caja.max = (Vector3){centro.x + tam.x/2, centro.y + tam.y/2, centro.z + tam.z/2};
    return caja;
}

//Devuelve 1 si el heroe, puesto en 'pos', choca con alguna pared
int choca_con_paredes(Vector3 pos,float tam,Pared paredes[],int n)
{
    BoundingBox caja_heroe = caja_de(pos,(Vector3){tam,tam,tam});

    for (int i = 0; i < n; i++)
    {
        BoundingBox caja_pared = caja_de(paredes[i].centro,paredes[i].tam);
        if (CheckCollisionBoxes(caja_heroe,caja_pared))
        {
            return 1;
        }
    }
    return 0;
}

//Main
int main(void)
{
    //Crea la ventana y el contexto de OpenGL
    InitWindow(ANCHO_VENTANA, ALTO_VENTANA, "Osu Adventure");

    //60 fpd para fluides
    SetTargetFPS(60);

    //Camara isometrica: en diagonal, arriba del heroe, con proyeccion ortografica
    Camera3D camara = { 0 };
    camara.position = (Vector3){ 10.0f, 10.0f, 10.0f };  //la posición de la camara en el mundo
    camara.target = (Vector3){ 0.0f, 0.0f, 0.0f };     //a donde mira
    camara.up = (Vector3){ 0.0f, 1.0f, 0.0f };     //que direccion es "arriba"
    camara.fovy = 14.0f;  // la altura de la ventada
    camara.projection = CAMERA_ORTHOGRAPHIC; //la proyeccion ortografica (sin perspectiva)

    //El heroe (que en este ejemplo es un cubo rojo) empieza en el centro del mapa, con un tamaño de 1 y velocidad de 5 unidades por segundo.
    Heroe heroe = { { 0.0f, 0.5f, 0.0f }, 1.0f, 5.0f };

    //Paredes del escenario de prueba
    Pared paredes[NUM_PAREDES] = {
        { { -4.0f, 1.0f, -3.0f }, { 6.0f, 2.0f, 1.0f }, GRAY  },
        { {  5.0f, 1.0f,  2.0f }, { 1.0f, 2.0f, 6.0f }, GRAY  },
        { {  3.0f, 1.0f, -6.0f }, { 1.0f, 2.0f, 4.0f }, GRAY  },
        { { -2.0f, 0.5f,  4.0f }, { 2.0f, 1.0f, 2.0f }, BROWN },   // una caja
    };

    //La direcciones de la camara sobre el piso. Como la camara esta en diagonal,
    //"arriba en la pantalla" es el vector (-1, 0, -1) del mundo (normalizado)
    const Vector3 ADELANTE = { -0.7071f, 0.0f, -0.7071f };
    const Vector3 DERECHA  = {  0.7071f, 0.0f, -0.7071f };

    //La distancia fija de la camara al heroe (para seguirlo)
    const Vector3 DISTANCIA_CAMARA = { 10.0f, 10.0f, 10.0f };

    //Este es el ciclo principal del juego y se repite hasta cerrar la ventana o presionar ESC
    //Es decir nuestro GlutMainLoop pero con raylib 
    while (!WindowShouldClose())
    {
        //1.ACTUALIZAR 

        // Tiempo que tardo el ultimo cuadro (en segundos, ~0.016 a 60 FPS).
        // Multiplicar por dt hace que la velocidad sea igual en cualquier PC.
        float dt = GetFrameTime();

        //Esta funcion es para leer el teclado y mover al heroe
        float en_x = 0.0f;//-1 izquierda,+1 derecha
        float en_y = 0.0f; //-1 abajo,+1 arriba
        if (IsKeyDown(KEY_D)) en_x += 1.0f;
        if (IsKeyDown(KEY_A)) en_x -= 1.0f;
        if (IsKeyDown(KEY_W)) en_y += 1.0f;
        if (IsKeyDown(KEY_S)) en_y -= 1.0f;

        //Esto convierte la direccion de la pantalla a direccion del mundo ya que la camara esta en diagonal
        float mov_x = DERECHA.x * en_x + ADELANTE.x * en_y;
        float mov_z = DERECHA.z * en_x + ADELANTE.z * en_y;

        //Normalizamos para que la velocidad sea la misma en diagonal y en horizontal/vertical
        float largo = sqrtf(mov_x * mov_x + mov_z * mov_z);
        if (largo > 0.0f)
        {
            mov_x /= largo;
            mov_z /= largo;
        }

        //Movemos un eje a la vez ya que si movemos ambos a la vez, el heroe puede atravesar paredes en las esquinas
        Vector3 nueva = heroe.pos;

        nueva.x += mov_x * heroe.velocidad * dt;
        if (choca_con_paredes(nueva, heroe.tam, paredes, NUM_PAREDES))
        {
            nueva.x = heroe.pos.x; // si choca en x, entonces regresa a donde estaba en X
        }

        nueva.z += mov_z * heroe.velocidad * dt;
        if (choca_con_paredes(nueva, heroe.tam, paredes, NUM_PAREDES))
        {
            nueva.z = heroe.pos.z;   //si choca ahora en z, entonces regresa a donde estaba en Z
        }

        heroe.pos = nueva;

        //Ahora limitamos al heroe a que no se salga del mapa (aunque las paredes ya lo limitan)
        float limite = TAM_MAPA / 2 - heroe.tam / 2;
        if (heroe.pos.x >  limite) heroe.pos.x =  limite;
        if (heroe.pos.x < -limite) heroe.pos.x = -limite;
        if (heroe.pos.z >  limite) heroe.pos.z =  limite;
        if (heroe.pos.z < -limite) heroe.pos.z = -limite;

        //Suavizamos el movimiento de la camara para que siga al heroe, pero con un poco de retraso.
        float t = 5.0f * dt;
        if (t > 1.0f) t = 1.0f;
        camara.target.x += (heroe.pos.x - camara.target.x) * t;
        camara.target.z += (heroe.pos.z - camara.target.z) * t;
        camara.position.x = camara.target.x + DISTANCIA_CAMARA.x;
        camara.position.y = camara.target.y + DISTANCIA_CAMARA.y;
        camara.position.z = camara.target.z + DISTANCIA_CAMARA.z;

        // DIBUJAR
        BeginDrawing();

            ClearBackground((Color){30, 30, 40, 255});   //El fondo (Azul oscuro)

            //Todo lo 3D va entre BeginMode3D y EndMode3D.
            //BeginMode3D activa la proyeccion de la camara y el z-buffer.
            BeginMode3D(camara);

                //Dibujamos el piso (un poco abajo de 0 para que no se pelee con la rejilla)
                DrawPlane((Vector3){0.0f, -0.01f, 0.0f}, (Vector2){ TAM_MAPA, TAM_MAPA }, (Color){70, 110, 60, 255});
                DrawGrid((int)TAM_MAPA, 1.0f);

                //Ahora las paredes
                for (int i = 0; i < NUM_PAREDES; i++)
                {
                    DrawCube(paredes[i].centro, paredes[i].tam.x, paredes[i].tam.y, paredes[i].tam.z, paredes[i].color);
                    DrawCubeWires(paredes[i].centro, paredes[i].tam.x, paredes[i].tam.y, paredes[i].tam.z, DARKGRAY);
                }

                //Dibujamos al heroe (por ahora un cubo rojo)
                DrawCube(heroe.pos, heroe.tam, heroe.tam, heroe.tam, (Color){ 200, 60, 60, 255 });
                DrawCubeWires(heroe.pos, heroe.tam, heroe.tam, heroe.tam, MAROON);

            EndMode3D();

            // Texto 2D encima de la escena 
            DrawText("WASD: moverse   ESC: salir", 10, 10, 20, RAYWHITE);
            DrawFPS(ANCHO_VENTANA - 90, 10);

        EndDrawing();
    }

    CloseWindow();
    return 0;
}