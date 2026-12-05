# Osu Adventure - Base de datos (BDA)

Base de datos del videojuego **Osu Adventure: La mascara de la mala suerte** (proyecto de Graficacion).
Guarda las partidas que exporta el juego, los puntajes por nivel, los rankings y la biblioteca de canciones del modo free play.

- **Motor:** MongoDB (replica set de un nodo, con autenticacion y roles)
- **Aplicacion:** Python + Streamlit
- **Juego:** https://github.com/Jpi9525/Osu_adventure

## Clonacion

```bash
git clone https://github.com/Jpi9525/Osu_adventure_BDA.git
cd Osu_adventure_BDA
```

## Dependencias

- MongoDB Community Server 8.x y mongosh
- Python 3.11 o 3.12

```bash
pip install -r requirements.txt
```

## Configuracion de MongoDB

_(Pendiente: replica set, creacion de la base, usuarios y roles. Se completa en los siguientes commits.)_

## Ejecucion

1. Copia `.env.example` como `.env` y pon tus datos.
2. Corre la aplicacion:

```bash
streamlit run src/app.py
```

## Estructura

| Carpeta | Contenido |
| --- | --- |
| `src/` | Aplicacion de Streamlit y logica de conexion y consultas |
| `scripts/` | Scripts de mongosh: creacion de la base, usuarios, consultas |
| `data/` | Generador de datos sinteticos y partidas de ejemplo del juego |
| `doc/` | Documento final, diagramas y diccionario de datos |

## Evidencias

_(Pendiente: capturas de la aplicacion y de las consultas.)_
