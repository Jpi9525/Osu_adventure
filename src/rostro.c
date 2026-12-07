/*
    Implementacion del rostro: el grafo, la triangulacion de Delaunay, las expresiones,
    la textura procedural y el dibujo en 3D con rlgl (el equivalente de glBegin / glEnd en raylib)
*/

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "raylib.h"
#include "rlgl.h"
#include "rostro.h"
#include "luz.h" //la luz compartida (materiales y piezas con luz)

#define MAX_NOMBRE 24 //maximo numero de caracteres del nombre de un vertice
#define MAX_TRIANGULOS 512 //maximo numero de triangulos de Delaunay
#define TEX_TAM 128 //la textura es de 128 x 128
#define TAM_LIENZO 256 //el lienzo donde se dibuja el rostro es de 256 x 256
#define COLOR_MASCARA (Color){95, 55, 150, 255} //color base de la mascara (morado)
#define COLOR_PIEL_BRUJO (Color){170, 150, 135, 255} //piel palida del brujo (la que se ve detras de su mascara negra)
#define COLOR_SOMBRERO (Color){55, 40, 110, 255} //sombrero y tunica del brujo


//1.- Estructura de datos

//Puntos del rostro (nodos del grafo)
typedef struct Punto
{
    float x; //eje horizontal
    float y; //eje vertical
    float z; //profundidad
} Punto;

//Vertices del grafo: cada uno tiene un id, un nombre y sus coordenadas
typedef struct Vertice
{
    int id; //identificador del nodo
    char nombre[MAX_NOMBRE]; //nombre de la region facial
    Punto base; //coordenadas del rostro serio
} Vertice;

//Triangulos de la malla: cada uno tiene tres ids de sus vertices
typedef struct Triangulo
{
    int a, b, c;
} Triangulo;

//Tabla de los 76 vertices del rostro (nodos del grafo)
static Vertice rostro[N_VERTICES] = {
    { 0, "FrenteCentro",         {-0.0368f,  0.8743f, 0.0f}},
    { 1, "SienIzq",              { 0.1578f,  0.8750f, 0.0f}},
    { 2, "TemporalIzq",          { 0.4830f,  0.7869f, 0.0f}},
    { 3, "PomuloIzq",            { 0.6922f,  0.2630f, 0.0f}},
    { 4, "MandibulaIzq",         { 0.6478f, -0.2183f, 0.0f}},
    { 5, "MaxilarIzq",           { 0.5499f, -0.5312f, 0.0f}},
    { 6, "MentonIzq",            { 0.3903f, -0.7156f, 0.0f}},
    { 7, "MentonCentro",         { 0.0104f, -0.8750f, 0.0f}},
    { 8, "MentonDer",            {-0.3456f, -0.7174f, 0.0f}},
    { 9, "MaxilarDer",           {-0.4924f, -0.5393f, 0.0f}},
    {10, "MandibulaDer",         {-0.6060f, -0.2426f, 0.0f}},
    {11, "PomuloDer",            {-0.6896f,  0.2209f, 0.0f}},
    {12, "TemporalDer",          {-0.5345f,  0.7509f, 0.0f}},
    {13, "SienDer",              {-0.2284f,  0.8609f, 0.0f}},
    {14, "CejaIzqExt",           { 0.5700f,  0.4822f, 0.0f}},
    {15, "CejaIzqSupExt",        { 0.5068f,  0.5482f, 0.0f}},
    {16, "CejaIzqSup",           { 0.4051f,  0.5846f, 0.0f}},
    {17, "CejaIzqSupInt",        { 0.2735f,  0.5774f, 0.0f}},
    {18, "CejaIzqInt",           { 0.1234f,  0.5535f, 0.0f}},
    {19, "CejaDerExt",           {-0.6073f,  0.4437f, 0.0f}},
    {20, "CejaDerSupExt",        {-0.5555f,  0.5136f, 0.0f}},
    {21, "CejaDerSup",           {-0.4639f,  0.5558f, 0.0f}},
    {22, "CejaDerSupInt",        {-0.3378f,  0.5567f, 0.0f}},
    {23, "CejaDerInt",           {-0.1906f,  0.5424f, 0.0f}},
    {24, "OjoIzqExt",            { 0.4335f,  0.3084f, 0.0f}},
    {25, "OjoIzqParpSupExt",     { 0.3699f,  0.3521f, 0.0f}},
    {26, "OjoIzqParpSupInt",     { 0.2672f,  0.3564f, 0.0f}},
    {27, "OjoIzqInt",            { 0.1577f,  0.2831f, 0.0f}},
    {28, "OjoIzqParpInfInt",     { 0.2606f,  0.2710f, 0.0f}},
    {29, "OjoIzqParpInfExt",     { 0.3594f,  0.2731f, 0.0f}},
    {30, "OjoDerExt",            {-0.4505f,  0.2795f, 0.0f}},
    {31, "OjoDerParpSupExt",     {-0.3930f,  0.3262f, 0.0f}},
    {32, "OjoDerParpSupInt",     {-0.2935f,  0.3395f, 0.0f}},
    {33, "OjoDerInt",            {-0.1837f,  0.2764f, 0.0f}},
    {34, "OjoDerParpInfInt",     {-0.2866f,  0.2537f, 0.0f}},
    {35, "OjoDerParpInfExt",     {-0.3839f,  0.2498f, 0.0f}},
    {36, "NarizRaiz",            {-0.0253f,  0.3496f, 0.0f}},
    {37, "NarizPuente",          {-0.0235f,  0.1910f, 0.0f}},
    {38, "NarizPunta",           {-0.0199f, -0.0326f, 0.0f}},
    {39, "NarizAlaIzq",          { 0.1582f, -0.1612f, 0.0f}},
    {40, "NarizAlaDer",          {-0.1724f, -0.1679f, 0.0f}},
    {41, "NarizBase",            {-0.0118f, -0.1761f, 0.0f}},
    {42, "ComisuraIzq",          { 0.2636f, -0.4204f, 0.0f}},
    {43, "LabSupIzqExt",         { 0.1974f, -0.3825f, 0.0f}},
    {44, "LabSupIzq",            { 0.0717f, -0.3384f, 0.0f}},
    {45, "ArcoCupido",           {-0.0023f, -0.3575f, 0.0f}},
    {46, "LabSupDer",            {-0.0761f, -0.3411f, 0.0f}},
    {47, "LabSupDerExt",         {-0.1928f, -0.3863f, 0.0f}},
    {48, "ComisuraDer",          {-0.2560f, -0.4232f, 0.0f}},
    {49, "LabInfDerExt",         {-0.1925f, -0.4796f, 0.0f}},
    {50, "LabInfDer",            {-0.0744f, -0.5394f, 0.0f}},
    {51, "LabInfCentro",         { 0.0015f, -0.5468f, 0.0f}},
    {52, "LabInfIzq",            { 0.0793f, -0.5394f, 0.0f}},
    {53, "LabInfIzqExt",         { 0.2033f, -0.4809f, 0.0f}},
    {54, "BocaIntIzq",           { 0.2421f, -0.4211f, 0.0f}},
    {55, "BocaIntSup",           { 0.0012f, -0.4311f, 0.0f}},
    {56, "BocaIntDer",           {-0.2324f, -0.4240f, 0.0f}},
    {57, "BocaIntInf",           { 0.0002f, -0.4348f, 0.0f}},
    {58, "Entrecejo",            {-0.0336f,  0.5480f, 0.0f}},
    {59, "FrenteCentroMedia",    {-0.0353f,  0.7274f, 0.0f}},
    {60, "FrenteBajaIzq",        { 0.2938f,  0.7153f, 0.0f}},
    {61, "FrenteBajaDer",        {-0.3579f,  0.6931f, 0.0f}},
    {62, "FrenteAltaIzq",        { 0.0605f,  0.8746f, 0.0f}},
    {63, "FrenteAltaDer",        {-0.1326f,  0.8676f, 0.0f}},
    {64, "PomuloAltoIzq",        { 0.5258f,  0.2681f, 0.0f}},
    {65, "PomuloAltoDer",        {-0.5368f,  0.2354f, 0.0f}},
    {66, "MejillaIzq",           { 0.4275f, -0.1926f, 0.0f}},
    {67, "MejillaDer",           {-0.4109f, -0.2090f, 0.0f}},
    {68, "MejillaBajaIzq",       { 0.4068f, -0.4758f, 0.0f}},
    {69, "MejillaBajaDer",       {-0.3742f, -0.4813f, 0.0f}},
    {70, "SurcoIzq",             { 0.4136f, -0.1812f, 0.0f}},
    {71, "SurcoDer",             {-0.4077f, -0.1978f, 0.0f}},
    {72, "SurcoBajoIzq",         { 0.3270f, -0.5680f, 0.0f}},
    {73, "SurcoBajoDer",         {-0.3008f, -0.5703f, 0.0f}},
    {74, "MentonAltoIzq",        { 0.1262f, -0.6386f, 0.0f}},
    {75, "MentonAltoDer",        {-0.1114f, -0.6378f, 0.0f}}

};

//Matriz de adyacencia del grafo: 1 si hay arista, 0 si no
static int adyacencia[N_VERTICES][N_VERTICES];
static int total_aristas = 0;

//Tabla de los triangulos de Delaunay: cada uno tiene tres ids de sus vertices
static Triangulo malla[MAX_TRIANGULOS];
static int total_triangulos = 0;


//2.- Operaciones sobre el grafo

//Agrega una arista entre los vertices a y b. Si ya existia, no hace nada
static void agregar_arista(int a, int b)
{
    if (a < 0 || b < 0 || a >= N_VERTICES || b >= N_VERTICES)
    {
        return;
    }
    if (a == b)
    {
        return;
    }

    if (adyacencia[a][b] == 1)
    {
        return;
    }

    adyacencia[a][b] = 1;
    adyacencia[b][a] = 1;
    total_aristas++;
}

//Conecta una cadena de ids desde: (ids[0] - ids[1] - ... ) hasta: ids[n-1],
//y si cerrar==1, conecta ids[n-1] con ids[0].
static void conectar_cadena(int ids[], int n, int cerrar)
{
    for (int i = 0; i < n - 1; i++)
    {
        agregar_arista(ids[i], ids[i + 1]);
    }
    if (cerrar && n > 2)
    {
        agregar_arista(ids[n - 1], ids[0]);
    }
}


//3.- Triangulacion de Delaunay

/*La circuncirculo es el circulo que pasa por los tres puntos a, b y c,
esto nos ayuda a determinar si un triangulo es de Delaunay y poder determinar si un punto cae dentro de el.*/
static int circuncirculo(Punto a, Punto b, Punto c, Punto *centro, float *radio2)
{
    //Primero calculamos el determinante de la matriz de coordenadas de los tres puntos
    float d = 2.0f * (a.x * (b.y - c.y) + b.x * (c.y - a.y) + c.x * (a.y - b.y));

    //Si el determinante es cero, los puntos son colineales(osea que estan sobre una misma linea) y no se puede formar un circuncirculo
    if (fabsf(d) < 1e-9f)
    {
        return 0;
    }

    //De otra manera, calculamos el centro del circuncirculo y el radio al cuadrado con las siguientes formulas:
    float a2 = a.x * a.x + a.y * a.y;
    float b2 = b.x * b.x + b.y * b.y;
    float c2 = c.x * c.x + c.y * c.y;

    //Calculamos el centro del circuncirculo usando las coordenadas de los tres puntos
    centro->x = (a2 * (b.y - c.y) + b2 * (c.y - a.y) + c2 * (a.y - b.y)) / d;
    centro->y = (a2 * (c.x - b.x) + b2 * (a.x - c.x) + c2 * (b.x - a.x)) / d;

    //Y por ultimo calculamos el radio al cuadrado del circuncirculo usando la distancia entre el centro y uno de los puntos
    float dx = a.x - centro->x;
    float dy = a.y - centro->y;
    *radio2 = dx * dx + dy * dy;

    return 1;
}

/*Aqui calculamos los triangulos de Delaunay, que pasaron el filtro de la circuncirculo,
y los guardamos en la tabla de triangulos*/
static void triangular_delaunay(void)
{
    total_triangulos = 0;
    // 3 ciclos for anidados para recorrer todas las combinaciones de los 3 puntos del rostro
    for (int i = 0; i < N_VERTICES - 2; i++)
    {
        for (int j = i + 1; j < N_VERTICES - 1; j++)
        {
            for (int k = j + 1; k < N_VERTICES; k++)
            {
                Punto centro;
                float radio2;
                //Si los tres puntos no forman un circuncirculo, continuamos con la siguiente combinacion
                if (!circuncirculo(rostro[i].base, rostro[j].base, rostro[k].base, &centro, &radio2))
                {
                    continue;
                }
                int valido = 1; //Primero arranca suponiendo que es valido.
                //Ahora verificamos que ningun otro punto del rostro caiga dentro del circuncirculo formado por los tres puntos
                for (int m = 0; m < N_VERTICES; m++)
                {
                    if (m == i || m == j || m == k)
                    {
                        continue;
                    }
                    //Calculamos la distancia al cuadrado entre el centro del circuncirculo y el punto m
                    //Si esta distancia es menor al radio al cuadrado, entonces el punto m cae dentro del circuncirculo y el triangulo no es valido
                    float dx = rostro[m].base.x - centro.x;
                    float dy = rostro[m].base.y - centro.y;
                    if (dx * dx + dy * dy < radio2 - 1e-6f) // el -1e-6f es para evitar problemas de precision numerica
                    {
                        valido = 0;
                        break;
                    }
                }
                //Por ultimo, si el triangulo es valido y no hemos alcanzado el maximo de triangulos, lo agregamos a la tabla de triangulos
                if (valido && total_triangulos < MAX_TRIANGULOS)
                {
                    float cruz = (rostro[j].base.x - rostro[i].base.x) * (rostro[k].base.y - rostro[i].base.y)
                               - (rostro[j].base.y - rostro[i].base.y) * (rostro[k].base.x - rostro[i].base.x);

                    malla[total_triangulos].a = i;
                    if (cruz > 0)
                    {
                        malla[total_triangulos].b = j;
                        malla[total_triangulos].c = k;
                    }
                    else
                    {
                        malla[total_triangulos].b = k;
                        malla[total_triangulos].c = j;
                    }
                    total_triangulos++;
                }
            }
        }
    }
}


//4.- Construir el grafo

static void construir_grafo(void)
{
    //Ponemos toda la matriz de adyacencia en cero: arrancamos sin ninguna arista
    for (int i = 0; i < N_VERTICES; i++)
    {
        for (int j = 0; j < N_VERTICES; j++)
        {
            adyacencia[i][j] = 0;
        }
    }
    total_aristas = 0;
    triangular_delaunay();
    //Primero, cada triangulo de Delaunay aporta sus tres lados como aristas
    //Casi todos los lados los comparten dos triangulos vecinos, pero agregar_arista ignora los repetidos
    for (int t = 0; t < total_triangulos; t++)
    {
        agregar_arista(malla[t].a, malla[t].b);
        agregar_arista(malla[t].b, malla[t].c);
        agregar_arista(malla[t].c, malla[t].a);
    }

    //Despues, agregamos las aristas de las cadenas de puntos que forman los rasgos faciales
    int ovalo[] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13};
    int ojo_izq[] = {24,25,26,27,28,29};
    int ojo_der[] = {30,31,32,33,34,35};
    int labio[] = {42,43,44,45,46,47,48,49,50,51,52,53};
    int boca_int[] = {54,55,56,57};
    int ceja_izq[] = {14,15,16,17,18};
    int ceja_der[] = {19,20,21,22,23};
    int puente[] = {36,37,38};

    //Y los conectamos con la funcion conectar_cadena, que agrega aristas entre los puntos de cada cadena y cierra la cadena si es necesario
    conectar_cadena(ovalo, 14, 1);
    conectar_cadena(ojo_izq, 6, 1);
    conectar_cadena(ojo_der, 6, 1);
    conectar_cadena(labio, 12, 1);
    conectar_cadena(boca_int, 4, 1);
    conectar_cadena(ceja_izq, 5, 0);
    conectar_cadena(ceja_der, 5, 0);
    conectar_cadena(puente, 3, 0);

    //Ya por ultimo, agregamos las aristas que conectan los puntos de la nariz, que no forman una cadena cerrada
    agregar_arista(38, 39);  agregar_arista(38, 40);
    agregar_arista(39, 41);  agregar_arista(41, 40);
}

static void sumar_z(int ids[], int n, float dz)
{
    for (int i = 0; i < n; i++)
    {
        rostro[ids[i]].base.z += dz;
    }
}

//Le da volumen al rostro: un ovalo (como media esfera) y luego la nariz sale, los ojos se hunden, etc.
static void asignar_profundidad(void)
{
    for (int i = 0; i < N_VERTICES; i++)
    {
        float ex = rostro[i].base.x / 0.80f;
        float ey = rostro[i].base.y / 0.98f;
        float d = 1.0f - ex * ex - ey * ey;
        if (d < 0.0f) d = 0.0f;
        rostro[i].base.z = 0.50f * sqrtf(d) - 0.32f;
    }

    rostro[36].base.z += 0.04f;
    rostro[37].base.z += 0.12f;
    rostro[38].base.z += 0.22f;
    rostro[39].base.z += 0.07f;
    rostro[40].base.z += 0.07f;
    rostro[41].base.z += 0.10f;

    int ojos[] = {24,25,26,27,28,29,30,31,32,33,34,35};
    sumar_z(ojos, 12, -0.06f);

    int cejas[] = {14,15,16,17,18,19,20,21,22,23,58};
    sumar_z(cejas, 11, 0.03f);

    int labios[] = {42,43,44,45,46,47,48,49,50,51,52,53};
    sumar_z(labios, 12, 0.03f);
    int boca[] = {54,55,56,57};
    sumar_z(boca, 4, -0.02f);

    int menton[] = {7,74,75};
    sumar_z(menton, 3, 0.06f);

    int pomulos[] = {3,11,64,65};
    sumar_z(pomulos, 4, 0.05f);
    int mejillas[] = {66,67,70,71};
    sumar_z(mejillas, 4, -0.05f);
}

//Se llama una sola vez al iniciar el juego
void rostro_iniciar_grafo(void)
{
    asignar_profundidad();
    construir_grafo();
}

void rostro_imprimir_resumen(void)
{
    printf("Grafo del rostro: %d vertices, %d aristas, %d triangulos de Delaunay\n", N_VERTICES, total_aristas, total_triangulos);
}


//5.- Expresiones faciales
//Antes cada funcion escribia directo en actual[]. Ahora escribe en un arreglo 'o' (el objetivo)
//y el rostro se va moviendo hacia el poco a poco, asi el cambio de expresion se ve animado

static void mover(Vector3 *o, int id, float dx, float dy)
{
    o[id].x += dx;
    o[id].y += dy;
}

static void aplicar_rasgos_villano(Vector3 *o)
{
    mover(o, 18,  0.000f, -0.025f);
    mover(o, 17,  0.000f, -0.010f);
    mover(o, 23,  0.000f, -0.025f);
    mover(o, 22,  0.000f, -0.010f);
    mover(o, 58,  0.000f, -0.015f);

    mover(o, 3,   0.030f,  0.010f);
    mover(o, 11, -0.030f,  0.010f);
    mover(o, 64,  0.020f,  0.010f);
    mover(o, 65, -0.020f,  0.010f);

    mover(o, 4,  -0.020f,  0.000f);
    mover(o, 10,  0.020f,  0.000f);
    mover(o, 5,  -0.015f,  0.000f);
    mover(o, 9,   0.015f,  0.000f);
    mover(o, 7,   0.000f, -0.045f);
}

static void expresion_feliz(Vector3 *o)
{
    /*Se suben los 4 puntos de los parpados inferiores, para que los ojos
    queden mas entrecerrados. Eso es lo que hace que la sonrisa se vea real*/
    o[28].x =   0.2606f;   o[28].y =   0.2890f;
    o[29].x =   0.3594f;   o[29].y =   0.2911f;
    o[34].x =  -0.2866f;   o[34].y =   0.2717f;
    o[35].x =  -0.3839f;   o[35].y =   0.2678f;

    /*Se mueven 13 puntos de la boca: las comisuras suben y se abren hacia
    afuera, y el resto de los labios las sigue curvandose.*/
    o[42].x =   0.3086f;   o[42].y =  -0.3454f;
    o[43].x =   0.2174f;   o[43].y =  -0.3475f;
    o[44].x =   0.0817f;   o[44].y =  -0.3234f;
    o[46].x =  -0.0861f;   o[46].y =  -0.3261f;
    o[47].x =  -0.2128f;   o[47].y =  -0.3513f;
    o[48].x =  -0.3010f;   o[48].y =  -0.3482f;
    o[49].x =  -0.2125f;   o[49].y =  -0.4296f;
    o[50].x =  -0.0844f;   o[50].y =  -0.5214f;
    o[51].x =   0.0015f;   o[51].y =  -0.5518f;
    o[52].x =   0.0893f;   o[52].y =  -0.5214f;
    o[53].x =   0.2233f;   o[53].y =  -0.4309f;
    o[54].x =   0.2771f;   o[54].y =  -0.3561f;
    o[56].x =  -0.2674f;   o[56].y =  -0.3590f;

    //Se suben los 8 puntos de mejillas y pomulos para que se arqueen
    o[64].x =   0.5358f;   o[64].y =   0.2981f;
    o[65].x =  -0.5468f;   o[65].y =   0.2654f;
    o[66].x =   0.4475f;   o[66].y =  -0.1376f;
    o[67].x =  -0.4309f;   o[67].y =  -0.1540f;
    o[68].x =   0.4218f;   o[68].y =  -0.4358f;
    o[69].x =  -0.3892f;   o[69].y =  -0.4413f;
    o[70].x =   0.4436f;   o[70].y =  -0.1512f;
    o[71].x =  -0.4377f;   o[71].y =  -0.1678f;
}

static void expresion_enojada(Vector3 *o)
{
    /*Se mueven los 10 puntos de las cejas: las puntas internas bajan y se
    acercan al centro, y las externas suben. Eso forma el ceno fruncido*/
    o[14].x =   0.5700f;   o[14].y =   0.4972f;
    o[15].x =   0.5068f;   o[15].y =   0.5532f;
    o[16].x =   0.3951f;   o[16].y =   0.5596f;
    o[17].x =   0.2535f;   o[17].y =   0.5224f;
    o[18].x =   0.0934f;   o[18].y =   0.4785f;
    o[19].x =  -0.6073f;   o[19].y =   0.4587f;
    o[20].x =  -0.5555f;   o[20].y =   0.5186f;
    o[21].x =  -0.4539f;   o[21].y =   0.5308f;
    o[22].x =  -0.3178f;   o[22].y =   0.5017f;
    o[23].x =  -0.1606f;   o[23].y =   0.4674f;

    //Se bajan los 4 puntos de los parpados superiores para dar la mirada tensa
    o[25].x =   0.3699f;   o[25].y =   0.3321f;
    o[26].x =   0.2672f;   o[26].y =   0.3364f;
    o[31].x =  -0.3930f;   o[31].y =   0.3062f;
    o[32].x =  -0.2935f;   o[32].y =   0.3195f;

    /*Se mueven 10 puntos de la boca: se angosta acercando las comisuras al
    centro, y el labio inferior sube para apretar contra el superior*/
    o[42].x =   0.2336f;   o[42].y =  -0.4304f;
    o[44].x =   0.0717f;   o[44].y =  -0.3464f;
    o[45].x =  -0.0023f;   o[45].y =  -0.3695f;
    o[46].x =  -0.0761f;   o[46].y =  -0.3491f;
    o[48].x =  -0.2260f;   o[48].y =  -0.4332f;
    o[50].x =  -0.0744f;   o[50].y =  -0.5294f;
    o[51].x =   0.0015f;   o[51].y =  -0.5348f;
    o[52].x =   0.0793f;   o[52].y =  -0.5294f;
    o[54].x =   0.2171f;   o[54].y =  -0.4291f;
    o[56].x =  -0.2074f;   o[56].y =  -0.4320f;

    //Se baja el punto del entrecejo (1) para marcar la tension
    o[58].x =  -0.0336f;   o[58].y =   0.5180f;
}

static void expresion_triste(Vector3 *o)
{
    /*Se mueven los 10 puntos de las cejas al reves que en el enojo: las
    puntas internas suben y las externas caen*/
    o[14].x =   0.5700f;   o[14].y =   0.4472f;
    o[15].x =   0.5068f;   o[15].y =   0.5282f;
    o[16].x =   0.4051f;   o[16].y =   0.5946f;
    o[17].x =   0.2785f;   o[17].y =   0.6174f;
    o[18].x =   0.1284f;   o[18].y =   0.6135f;
    o[19].x =  -0.6073f;   o[19].y =   0.4087f;
    o[20].x =  -0.5555f;   o[20].y =   0.4936f;
    o[21].x =  -0.4639f;   o[21].y =   0.5658f;
    o[22].x =  -0.3428f;   o[22].y =   0.5967f;
    o[23].x =  -0.1956f;   o[23].y =   0.6024f;

    //Se bajan los 4 puntos de los parpados superiores para la mirada caida
    o[25].x =   0.3699f;   o[25].y =   0.3371f;
    o[26].x =   0.2672f;   o[26].y =   0.3414f;
    o[31].x =  -0.3930f;   o[31].y =   0.3112f;
    o[32].x =  -0.2935f;   o[32].y =   0.3245f;

    /*Se mueven 8 puntos de la boca para que las comisuras caigan y
    arrastren los labios hacia abajo*/
    o[42].x =   0.2436f;   o[42].y =  -0.4904f;
    o[43].x =   0.1874f;   o[43].y =  -0.4275f;
    o[47].x =  -0.1828f;   o[47].y =  -0.4313f;
    o[48].x =  -0.2360f;   o[48].y =  -0.4932f;
    o[49].x =  -0.1825f;   o[49].y =  -0.5096f;
    o[53].x =   0.1933f;   o[53].y =  -0.5109f;
    o[54].x =   0.2271f;   o[54].y =  -0.4811f;
    o[56].x =  -0.2174f;   o[56].y =  -0.4840f;

    //Se bajan los 4 puntos de las mejillas para acompanar la caida
    o[66].x =   0.4275f;   o[66].y =  -0.2126f;
    o[67].x =  -0.4109f;   o[67].y =  -0.2290f;
    o[70].x =   0.4136f;   o[70].y =  -0.2012f;
    o[71].x =  -0.4077f;   o[71].y =  -0.2178f;
}

//Calcula la expresion objetivo: partimos siempre del rostro serio, aplicamos la expresion y los rasgos del villano
void rostro_poner_expresion(Rostro *r, Expresion e)
{
    Vector3 *o = r->objetivo;
    for (int i = 0; i < N_VERTICES; i++)
    {
        o[i] = (Vector3){rostro[i].base.x, rostro[i].base.y, rostro[i].base.z};
    }

    if (e == EXPRESION_FELIZ) expresion_feliz(o);
    else if (e == EXPRESION_ENOJADA) expresion_enojada(o);
    else if (e == EXPRESION_TRISTE) expresion_triste(o);
    //EXPRESION_SERIA no mueve nada

    aplicar_rasgos_villano(o);
    r->expresion = e;
}

//Cada punto actual se acerca a su objetivo (el mismo lerp de la camara: A + (B - A) * t)
void rostro_actualizar(Rostro *r, float dt)
{
    float t = 12.0f * dt;
    if (t > 1.0f) t = 1.0f;
    for (int i = 0; i < N_VERTICES; i++)
    {
        r->actual[i].x += (r->objetivo[i].x - r->actual[i].x) * t;
        r->actual[i].y += (r->objetivo[i].y - r->actual[i].y) * t;
        r->actual[i].z += (r->objetivo[i].z - r->actual[i].z) * t;
    }
}


//6.- Textura procedural

//La piel del brujo: la misma que en GLUT (gris azulado con ruido, mas oscura en la orilla y en los ojos)
static Color pixel_brujo(int i, int j)
{
    float fx = 2.0f * j / (TEX_TAM - 1) - 1.0f;
    float fy = 2.0f * i / (TEX_TAM - 1) - 1.0f;

    int ruido = ((i * 7) ^ (j * 13)) & 7;
    float c = 62.0f + ruido;

    float borde = (fx * fx) / (0.75f * 0.75f) + (fy * fy) / (0.95f * 0.95f);
    if (borde > 0.6f)
    {
        c -= (borde - 0.6f) * 40.0f;
    }

    float ojo_x[2] = { 0.296f, -0.317f};
    float ojo_y[2] = { 0.312f,  0.293f};
    for (int o = 0; o < 2; o++)
    {
        float ox = (fx - ojo_x[o]) / 0.20f;
        float oy = (fy - ojo_y[o]) / 0.11f;
        float d  = sqrtf(ox * ox + oy * oy);
        if (d < 1.0f)
        {
            c *= 0.55f + 0.45f * d;
        }
    }

    if (c < 0.0f) c = 0.0f;
    if (c > 255.0f) c = 255.0f;
    float azul = c * 1.06f > 255.0f ? 255.0f : c * 1.06f;
    return (Color){(unsigned char)c, (unsigned char)c, (unsigned char)azul, 255};
}

//La mascara: morada, con ruido fino y grietas (las grietas son "venas" donde un seno se acerca a 0)
static Color pixel_mascara(int i, int j)
{
    float fx = 2.0f * j / (TEX_TAM - 1) - 1.0f;
    float fy = 2.0f * i / (TEX_TAM - 1) - 1.0f;

    int ruido = ((i * 11) ^ (j * 5)) & 15;
    float r = COLOR_MASCARA.r + ruido, g = COLOR_MASCARA.g + ruido * 0.5f, b = COLOR_MASCARA.b + ruido;

    //Grietas: dos ondas cruzadas; donde casi valen 0 se pinta una linea oscura
    float onda1 = sinf(fx * 9.0f + sinf(fy * 4.0f) * 1.5f);
    float onda2 = sinf(fy * 7.0f - fx * 3.0f + sinf(fx * 5.0f));
    if (fabsf(onda1) < 0.05f || fabsf(onda2) < 0.04f)
    {
        r *= 0.35f; g *= 0.35f; b *= 0.45f;
    }

    //Orilla mas oscura, como el borde de la mascara
    float borde = (fx * fx) / (0.75f * 0.75f) + (fy * fy) / (0.95f * 0.95f);
    if (borde > 0.7f)
    {
        float k = 1.0f - (borde - 0.7f) * 0.8f;
        if (k < 0.3f) k = 0.3f;
        r *= k; g *= k; b *= k;
    }
    return (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b, 255};
}

//Genera la imagen pixel por pixel y la sube a la tarjeta de video como textura
static Texture2D generar_textura_rostro(int es_mascara)
{
    Image img = GenImageColor(TEX_TAM, TEX_TAM, BLACK); //imagen en blanco (formato RGBA de 8 bits)
    Color *pixeles = (Color *)img.data; //acceso directo a sus pixeles

    for (int i = 0; i < TEX_TAM; i++)
    {
        for (int j = 0; j < TEX_TAM; j++)
        {
            pixeles[i * TEX_TAM + j] = es_mascara ? pixel_mascara(i, j) : pixel_brujo(i, j);
        }
    }

    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img); //la imagen ya se copio a la textura, la de la memoria normal ya no hace falta
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    return tex;
}

void rostro_crear(Rostro *r, int es_mascara)
{
    r->es_mascara = es_mascara;
    r->textura = generar_textura_rostro(es_mascara);
    r->lienzo = LoadRenderTexture(TAM_LIENZO, TAM_LIENZO);

    //Arranca serio y ya en su lugar (sin animacion)
    rostro_poner_expresion(r, EXPRESION_SERIA);
    memcpy(r->actual, r->objetivo, sizeof(r->actual));
}

void rostro_destruir(Rostro *r)
{
    UnloadTexture(r->textura);
    UnloadRenderTexture(r->lienzo);
}


//7.- Dibujo en 3D

static int en_rango(int v, int inicio, int fin)
{
    return v >= inicio && v <= fin;
}

static int es_hueco_ojo(int t)
{
    int a = malla[t].a, b = malla[t].b, c = malla[t].c;
    if (en_rango(a, 24, 29) && en_rango(b, 24, 29) && en_rango(c, 24, 29)) return 1;
    if (en_rango(a, 30, 35) && en_rango(b, 30, 35) && en_rango(c, 30, 35)) return 1;
    return 0;
}

static int es_hueco_boca(int t)
{
    float cx = (rostro[malla[t].a].base.x + rostro[malla[t].b].base.x + rostro[malla[t].c].base.x) / 3.0f;
    float cy = (rostro[malla[t].a].base.y + rostro[malla[t].b].base.y + rostro[malla[t].c].base.y) / 3.0f;
    int dentro = 0;

    for (int i = 42, j = 53; i <= 53; j = i++)
    {
        float xi = rostro[i].base.x, yi = rostro[i].base.y;
        float xj = rostro[j].base.x, yj = rostro[j].base.y;
        if (((yi > cy) != (yj > cy)) && (cx < (xj - xi) * (cy - yi) / (yj - yi) + xi))
        {
            dentro = !dentro;
        }
    }
    return dentro;
}

//Elipsoide sin textura pero con luz (usa la esfera de luz.c)
static void elipsoide(Vector3 centro, Vector3 escala, Color color, MaterialLuz m)
{
    luz_esfera(centro, escala, (Texture2D){0}, color, m);
}

//Lo que no gira con la cabeza: el cuello y los hombros con hombreras de armadura (y la capa roja asomando)
static void dibujar_cuerpo_mascara(void)
{
    DrawCylinderEx((Vector3){0.0f, -0.65f, -0.6f}, (Vector3){0.0f, -1.25f, -0.6f}, 0.34f, 0.42f, 16, (Color){70, 74, 88, 255}); //cuello con la malla de la cofia
    elipsoide((Vector3){0.0f, -1.35f, -0.9f}, (Vector3){1.3f, 0.45f, 0.3f}, (Color){120, 30, 35, 255}, MAT_TELA); //la capa detras de los hombros
    elipsoide((Vector3){ 0.78f, -1.18f, -0.45f}, (Vector3){0.55f, 0.32f, 0.45f}, (Color){120, 122, 130, 255}, MAT_ACERO);
    elipsoide((Vector3){-0.78f, -1.18f, -0.45f}, (Vector3){0.55f, 0.32f, 0.45f}, (Color){120, 122, 130, 255}, MAT_ACERO);
}

//La cabeza detras de la mascara (gira con ella): la cofia de malla del caballero (la capucha de metal
//que cubre la cabeza), la sombra de la cara y los ojos brillando
static void dibujar_cabeza_mascara(void)
{
    //La cofia: un elipsoide gris acero mas grande que la mascara, asoma alrededor de ella (arriba y a los lados)
    elipsoide((Vector3){0.0f, 0.14f, -0.62f}, (Vector3){0.98f, 1.16f, 0.48f}, (Color){78, 82, 96, 255}, MAT_MALLA);

    //La sombra de la cara: oscura, es lo que se ve por los huecos de los ojos y la boca
    rlPushMatrix();
        rlTranslatef(0.0f, 0.0f, -0.30f);
        rlScalef(0.60f, 0.78f, 0.25f);
        DrawSphereEx((Vector3){0, 0, 0}, 1.0f, 16, 16, (Color){20, 12, 18, 255});
    rlPopMatrix();

    //Los ojos del heroe: entre la sombra y la mascara, brillan por los huecos.
    //La sombra y los ojos no usan luz a proposito: los ojos brillan solos (como si emitieran luz)
    DrawSphere((Vector3){ 0.29f, 0.30f, -0.07f}, 0.06f, (Color){255, 220, 90, 255});
    DrawSphere((Vector3){-0.31f, 0.28f, -0.07f}, 0.06f, (Color){255, 220, 90, 255});
}

//Centro de un grupo de vertices (con su posicion actual, asi sigue a la expresion)
static Vector3 centro_de(Rostro *r, int desde, int hasta)
{
    Vector3 c = {0, 0, 0};
    for (int i = desde; i <= hasta; i++)
    {
        c.x += r->actual[i].x;
        c.y += r->actual[i].y;
        c.z += r->actual[i].z;
    }
    int n = hasta - desde + 1;
    return (Vector3){c.x / n, c.y / n, c.z / n};
}

//Lo que no gira con la cabeza del brujo: el cuello y la tunica con orilla dorada
static void dibujar_cuerpo_brujo(void)
{
    DrawCylinderEx((Vector3){0.0f, -0.7f, -0.45f}, (Vector3){0.0f, -1.3f, -0.45f}, 0.3f, 0.36f, 16, COLOR_PIEL_BRUJO);
    elipsoide((Vector3){0.0f, -1.55f, -0.55f}, (Vector3){1.35f, 0.55f, 0.5f}, COLOR_SOMBRERO, MAT_TELA);
    elipsoide((Vector3){0.0f, -1.2f, -0.45f}, (Vector3){0.55f, 0.18f, 0.4f}, (Color){200, 160, 60, 255}, MAT_ACERO); //el cuello dorado
}

//Lo que va detras de la mascara negra del brujo: el craneo, las orejas, los ojos y la boca
static void dibujar_cabeza_brujo(Rostro *r)
{
    //El craneo en dos partes: una que sigue la forma de la cara por detras y otra mas atras (la nuca)
    elipsoide((Vector3){0.0f, 0.0f, -0.38f}, (Vector3){0.78f, 0.95f, 0.38f}, COLOR_PIEL_BRUJO, MAT_CUERO);
    elipsoide((Vector3){0.0f, 0.05f, -0.7f}, (Vector3){0.75f, 0.95f, 0.5f}, COLOR_PIEL_BRUJO, MAT_CUERO);
    elipsoide((Vector3){ 0.8f, 0.08f, -0.42f}, (Vector3){0.1f, 0.2f, 0.08f}, COLOR_PIEL_BRUJO, MAT_CUERO); //orejas
    elipsoide((Vector3){-0.8f, 0.08f, -0.42f}, (Vector3){0.1f, 0.2f, 0.08f}, COLOR_PIEL_BRUJO, MAT_CUERO);

    //Ojos: el blanco asoma por el hueco y la pupila (morada como su magia) va al frente
    int inicio[2] = {24, 30};
    for (int o = 0; o < 2; o++)
    {
        Vector3 c = centro_de(r, inicio[o], inicio[o] + 5);
        elipsoide((Vector3){c.x, c.y, c.z - 0.06f}, (Vector3){0.13f, 0.08f, 0.1f}, (Color){235, 230, 220, 255}, MAT_MASCARA);
        elipsoide((Vector3){c.x, c.y, c.z + 0.03f}, (Vector3){0.06f, 0.06f, 0.02f}, (Color){90, 30, 130, 255}, MAT_MASCARA);
    }

    //Boca: por el hueco de la mascara se ve su piel, sus labios y los dientes de arriba (sigue a la expresion)
    Vector3 boca = centro_de(r, 42, 53);
    Vector3 labio_sup = centro_de(r, 43, 47);
    elipsoide((Vector3){boca.x, boca.y, boca.z - 0.1f}, (Vector3){0.3f, 0.16f, 0.08f}, COLOR_PIEL_BRUJO, MAT_CUERO);
    elipsoide((Vector3){boca.x, boca.y, boca.z - 0.05f}, (Vector3){0.2f, 0.07f, 0.06f}, (Color){170, 70, 75, 255}, MAT_MASCARA); //labios
    elipsoide((Vector3){boca.x, boca.y, boca.z - 0.03f}, (Vector3){0.15f, 0.03f, 0.06f}, (Color){50, 12, 15, 255}, MAT_TELA); //la linea de la boca
    elipsoide((Vector3){labio_sup.x, labio_sup.y - 0.06f, labio_sup.z - 0.04f}, (Vector3){0.1f, 0.018f, 0.05f}, (Color){240, 235, 220, 255}, MAT_MASCARA); //dientes
}

//Lo que va enfrente de la cara del brujo: la barba, el bigote y el sombrero de mago
static void dibujar_adornos_brujo(Rostro *r)
{
    Color canas = {210, 210, 215, 255};
    //Barba: la parte de arriba redonda y abajo un cono que termina en punta (aplastado al frente con rlScalef)
    elipsoide((Vector3){0.0f, -0.86f, -0.05f}, (Vector3){0.46f, 0.3f, 0.3f}, canas, MAT_TELA);
    rlPushMatrix();
        rlTranslatef(0.0f, -1.5f, 0.05f);
        rlScalef(1.0f, 1.0f, 0.6f);
        luz_cilindro((Vector3){0, 0, 0}, 0.03f, 0.46f, 0.65f, (Texture2D){0}, canas, MAT_TELA);
    rlPopMatrix();

    //Cejas grises y pobladas encima de cada ojo (siguen a las cejas de la expresion)
    int ceja[2] = {14, 19};
    for (int k = 0; k < 2; k++)
    {
        Vector3 c = centro_de(r, ceja[k], ceja[k] + 4);
        elipsoide((Vector3){c.x, c.y + 0.02f, c.z + 0.04f}, (Vector3){0.2f, 0.05f, 0.06f}, canas, MAT_TELA);
    }

    //El bigote sigue al labio de arriba (sube y baja con la expresion)
    Vector3 labio_sup = centro_de(r, 43, 47);
    elipsoide((Vector3){labio_sup.x + 0.15f, labio_sup.y + 0.07f, labio_sup.z + 0.05f}, (Vector3){0.17f, 0.05f, 0.06f}, canas, MAT_TELA);
    elipsoide((Vector3){labio_sup.x - 0.15f, labio_sup.y + 0.07f, labio_sup.z + 0.05f}, (Vector3){0.17f, 0.05f, 0.06f}, canas, MAT_TELA);

    //Sombrero: el ala, la cinta dorada y el cono doblado en la punta
    rlPushMatrix();
        rlTranslatef(0.0f, 0.78f, -0.3f);
        rlRotatef(8.0f, 1, 0, 0); //el ala un poco hacia el frente para que se vea desde la camara
        luz_cilindro((Vector3){0, 0, 0}, 1.2f, 1.2f, 0.06f, (Texture2D){0}, COLOR_SOMBRERO, MAT_TELA);
        luz_cilindro((Vector3){0, 0.06f, 0}, 0.74f, 0.68f, 0.16f, (Texture2D){0}, (Color){200, 160, 60, 255}, MAT_ACERO);
        luz_cilindro((Vector3){0, 0.22f, 0}, 0.68f, 0.32f, 0.9f, (Texture2D){0}, COLOR_SOMBRERO, MAT_TELA);

        //Estrellitas en el sombrero (no usan luz para que brillen)
        DrawSphere((Vector3){0.32f, 0.55f, 0.48f}, 0.05f, (Color){255, 230, 120, 255});
        DrawSphere((Vector3){-0.28f, 0.8f, 0.36f}, 0.04f, (Color){255, 230, 120, 255});
        DrawSphere((Vector3){0.05f, 0.95f, 0.32f}, 0.035f, (Color){255, 230, 120, 255});

        rlTranslatef(0.0f, 1.12f, 0.0f);
        rlRotatef(-35.0f, 0, 0, 1); //la punta se dobla hacia un lado
        luz_cilindro((Vector3){0, 0, 0}, 0.32f, 0.0f, 0.7f, (Texture2D){0}, COLOR_SOMBRERO, MAT_TELA);
    rlPopMatrix();
}

//Dibuja la cabeza (si es la mascara) y la malla del rostro con la matriz que este activa.
//Asi el mismo dibujo sirve para el retrato del combate y para el caballero del mapa
void rostro_dibujar_3d(Rostro *r)
{
    MaterialLuz material = r->es_mascara ? MAT_MASCARA : MAT_CUERO; //la mascara brilla como porcelana, la piel no

    if (r->es_mascara)
    {
        dibujar_cabeza_mascara(); //lo que esta detras de la mascara: la cofia, la sombra y los ojos
    }
    else
    {
        dibujar_cabeza_brujo(r); //craneo, orejas, ojos y boca detras de la mascara
        dibujar_adornos_brujo(r); //barba, bigote y sombrero
    }

    rlSetTexture(r->textura.id); //igual que glBindTexture
    rlBegin(RL_TRIANGLES); //igual que glBegin(GL_TRIANGLES)
    for (int t = 0; t < total_triangulos; t++)
    {
        if (es_hueco_ojo(t) || es_hueco_boca(t)) continue; //los huecos de ojos y boca no se rellenan (las dos son mascaras)

        int ids[3] = {malla[t].a, malla[t].b, malla[t].c};
        Vector3 pa = r->actual[ids[0]], pb = r->actual[ids[1]], pc = r->actual[ids[2]];

        //Normal de la cara con producto cruz (igual que calcular_normales en GLUT)
        Vector3 u = {pb.x - pa.x, pb.y - pa.y, pb.z - pa.z};
        Vector3 v = {pc.x - pa.x, pc.y - pa.y, pc.z - pa.z};
        Vector3 n = {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
        float largo = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
        if (largo > 1e-9f) { n.x /= largo; n.y /= largo; n.z /= largo; }
        if (n.z < 0.0f) { n.x = -n.x; n.y = -n.y; n.z = -n.z; }

        //Iluminacion por cara (como GL_FLAT) con la luz compartida. El color multiplica a la textura (GL_MODULATE)
        Vector3 centro = {(pa.x + pb.x + pc.x) / 3.0f, (pa.y + pb.y + pc.y) / 3.0f, (pa.z + pb.z + pc.z) / 3.0f};
        Color c = luz_local(centro, n, material, WHITE);
        rlColor4ub(c.r, c.g, c.b, 255);

        for (int k = 0; k < 3; k++)
        {
            int id = ids[k];
            //Coordenada de textura con la posicion BASE: asi la textura se queda pegada a la piel
            rlTexCoord2f((rostro[id].base.x + 1.0f) * 0.5f, (rostro[id].base.y + 1.0f) * 0.5f);
            rlVertex3f(r->actual[id].x, r->actual[id].y, r->actual[id].z);
        }
    }
    rlEnd();
    rlSetTexture(rlGetTextureIdDefault()); //regresa a la textura blanca (ver usar_textura en luz.c)
}

//Dibuja el rostro dentro de su lienzo con una camara en perspectiva.
//giro = cuantos grados esta volteado el rostro a los lados (para que se note que es 3D)
void rostro_dibujar_en_lienzo(Rostro *r, float giro)
{
    Camera3D cam = {0};
    cam.position = (Vector3){0.0f, 0.0f, 2.7f};
    cam.target = (Vector3){0.0f, 0.0f, 0.0f};
    if (!r->es_mascara)
    {
        //El brujo necesita mas espacio arriba (sombrero) y abajo (barba): la camara se aleja y sube
        cam.position = (Vector3){0.0f, 1.0f, 4.5f};
        cam.target = (Vector3){0.0f, 0.5f, 0.0f};
    }
    cam.up = (Vector3){0.0f, 1.0f, 0.0f};
    cam.fovy = 45.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    luz_empezar_retrato(); //el retrato usa su propia luz de frente, no la del mapa
    BeginTextureMode(r->lienzo);
        ClearBackground(BLANK); //fondo transparente: se ve el marco del retrato detras
        BeginMode3D(cam);

            //Primero lo que no gira: hombros con armadura (mascara) o la tunica (brujo)
            if (r->es_mascara) dibujar_cuerpo_mascara();
            else dibujar_cuerpo_brujo();

            rlPushMatrix(); //igual que glPushMatrix
                rlRotatef(giro, 0.0f, 1.0f, 0.0f);
                rostro_dibujar_3d(r); //la cabeza gira junto con la mascara
            rlPopMatrix();

        EndMode3D();
    EndTextureMode();
    luz_terminar_retrato();
}
