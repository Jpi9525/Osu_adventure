//Cuenta del jugador (habla con el puente de python)
#ifndef CUENTA_H
#define CUENTA_H

int cuenta_hay_puente(void); //1 si puente.txt existe y trae la ruta
int cuenta_entrar(const char *usuario, const char *clave); //1 si la contrasena es correcta
void cuenta_salir(void); //vuelve a invitado y borra la contrasena de la memoria
int cuenta_activa(void); //1 = con cuenta, 0 = invitado
int cuenta_subir_partida(const char *archivo_json); //1 si se guardo en la base de datos
const char *cuenta_mensaje(void); //lo ultimo que contesto el puente (para mostrarlo)

#endif
