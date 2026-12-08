/*
    Cuenta del jugador. El juego no se conecta a MongoDB: le pide al puente de Python (scripts/puente.py de la rama bda)
    que revise la contrasena y que suba la partida. La ruta de la carpeta bda va en puente.txt (no se sube a git)
    El usuario y la contrasena se mandan por la entrada estandar del puente, nunca en la linea de comandos
*/
#ifndef CUENTA_H
#define CUENTA_H

int cuenta_hay_puente(void); //1 si puente.txt existe y trae la ruta
int cuenta_entrar(const char *usuario, const char *clave); //1 si la contrasena es correcta
void cuenta_salir(void); //vuelve a invitado y borra la contrasena de la memoria
int cuenta_activa(void); //1 = con cuenta, 0 = invitado
int cuenta_subir_partida(const char *archivo_json); //1 si se guardo en la base de datos
const char *cuenta_mensaje(void); //lo ultimo que contesto el puente (para mostrarlo)

#endif
