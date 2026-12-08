#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L //para popen en Linux con -std=c99
#endif
#include "cuenta.h"
#include "raylib.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#define SIN_ERRORES "2>nul"
#else
#define SIN_ERRORES "2>/dev/null"
#endif

#define ARCHIVO_CONFIG "puente.txt"
#define ARCHIVO_RESPUESTA "respuesta_puente.txt"

static char ruta_bda[512] = ""; //carpeta de la rama bda
static char python[512] = "python"; //el comando de python (o su ruta completa)
static char usuario_activo[32] = "";
static char clave_activa[64] = ""; //solo en memoria, nunca se escribe en un archivo
static char mensaje[256] = "";


// 1.- CONFIGURACION
//puente.txt tiene renglones clave=valor: ruta=C:\...\Osu_adventure_bda y (opcional) python=python
static int leer_config(void)
{
    FILE *f = fopen(ARCHIVO_CONFIG, "r");
    if (f == NULL) return 0;

    char renglon[512];
    while (fgets(renglon, sizeof(renglon), f) != NULL)
    {
        renglon[strcspn(renglon, "\r\n")] = '\0';
        if (strncmp(renglon, "ruta=", 5) == 0) snprintf(ruta_bda, sizeof(ruta_bda), "%s", renglon + 5);
        if (strncmp(renglon, "python=", 7) == 0) snprintf(python, sizeof(python), "%s", renglon + 7);
    }
    fclose(f);
    return ruta_bda[0] != '\0';
}

int cuenta_hay_puente(void)
{
    return leer_config();
}


// 2.- LLAMAR AL PUENTE
//Corre: python "<ruta>/scripts/puente.py" <orden> > respuesta_puente.txt
//Por el tubo (popen en modo "w") le escribe el usuario y la contrasena; la respuesta queda en el archivo
static int llamar_puente(const char *orden, const char *usuario, const char *clave)
{
    if (!leer_config())
    {
        snprintf(mensaje, sizeof(mensaje), "No hay %s, solo se puede jugar como invitado", ARCHIVO_CONFIG);
        return 0;
    }

    char comando[1800];
    snprintf(comando, sizeof(comando), "%s \"%s/scripts/puente.py\" %s > %s %s", python, ruta_bda, orden, ARCHIVO_RESPUESTA, SIN_ERRORES);
    remove(ARCHIVO_RESPUESTA);

    FILE *tubo = popen(comando, "w");
    if (tubo == NULL)
    {
        snprintf(mensaje, sizeof(mensaje), "No se pudo ejecutar el puente");
        return 0;
    }
    fprintf(tubo, "%s\n%s\n", usuario, clave);
    pclose(tubo); //espera a que termine el puente

    //La respuesta: "OK ..." o "ERROR mensaje"
    FILE *f = fopen(ARCHIVO_RESPUESTA, "r");
    char respuesta[256] = "";
    if (f != NULL)
    {
        if (fgets(respuesta, sizeof(respuesta), f) == NULL) respuesta[0] = '\0';
        fclose(f);
        remove(ARCHIVO_RESPUESTA);
    }
    respuesta[strcspn(respuesta, "\r\n")] = '\0';

    if (strncmp(respuesta, "OK", 2) == 0)
    {
        snprintf(mensaje, sizeof(mensaje), "%s", respuesta[2] == ' ' ? respuesta + 3 : "");
        return 1;
    }
    if (strncmp(respuesta, "ERROR ", 6) == 0) snprintf(mensaje, sizeof(mensaje), "%s", respuesta + 6);
    else snprintf(mensaje, sizeof(mensaje), "El puente no contesto (revisa python y la ruta de %s)", ARCHIVO_CONFIG);
    return 0;
}


// 3.- CUENTA
int cuenta_entrar(const char *usuario, const char *clave)
{
    if (!llamar_puente("verificar", usuario, clave)) return 0;
    snprintf(usuario_activo, sizeof(usuario_activo), "%s", usuario);
    snprintf(clave_activa, sizeof(clave_activa), "%s", clave);
    return 1;
}

void cuenta_salir(void)
{
    memset(clave_activa, 0, sizeof(clave_activa));
    usuario_activo[0] = '\0';
}

int cuenta_activa(void)
{
    return usuario_activo[0] != '\0';
}

//El puente esta en otra carpeta, por eso se le pasa la ruta completa del JSON
int cuenta_subir_partida(const char *archivo_json)
{
    if (!cuenta_activa() || archivo_json == NULL) return 0;
    char orden[700];
    snprintf(orden, sizeof(orden), "subir \"%s/%s\"", GetWorkingDirectory(), archivo_json);
    return llamar_puente(orden, usuario_activo, clave_activa);
}

const char *cuenta_mensaje(void)
{
    return mensaje;
}
