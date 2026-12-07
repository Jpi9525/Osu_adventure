"""
Genera las 3 canciones del juego y sus partituras.

Las melodias son de obras de DOMINIO PUBLICO (compositores que murieron hace mas de 100 anos):
  - tutorial: Himno a la alegria (Beethoven, Sinfonia 9, 1824)
  - nivel1:   En la gruta del rey de la montana (Grieg, Peer Gynt, 1875)
  - nivel2:   Tocata y fuga en re menor (atribuida a J. S. Bach, ~1704) + una parte original estilo tocata

El audio NO es una grabacion: se sintetiza aqui con senos y ruido (organo, cuerdas, campanas, tambores),
asi que tampoco hay derechos de interpretacion.

Como la cancion y la partitura salen de la MISMA lista de notas, las notas del juego caen exacto en la musica.

Uso (desde la carpeta del proyecto):  python tools/generar_canciones.py
Requiere: numpy y ffmpeg (para guardar en .ogg)
"""
import os
import subprocess
import numpy as np

SR = 44100
CARPETA_MUSICA = "assets/musica"
CARPETA_PARTITURAS = "assets/partituras"

# Area de ritmo del juego (main.c: AREA_RITMO = {420, 40, 820, 640}), dejando espacio para el anillo
X_MIN, X_MAX = 560, 1100
Y_MIN, Y_MAX = 180, 540


def midi(n):
    return 440.0 * 2 ** ((n - 69) / 12)


# ---------------------------------------------------------------- instrumentos

def envolvente(n, ataque, caida):
    t = np.arange(n) / SR
    e = np.exp(-t / caida)
    k = max(1, int(ataque * SR))
    e[:k] *= np.linspace(0, 1, k)
    return e


def campana(f, dur):
    n = int(max(dur, 0.8) * SR)
    t = np.arange(n) / SR
    return (np.sin(2 * np.pi * f * t) + 0.4 * np.sin(2 * np.pi * f * 2.76 * t) + 0.2 * np.sin(2 * np.pi * f * 5.4 * t)) * np.exp(-t / 0.35)


def piano(f, dur):
    n = int((dur + 0.4) * SR)
    t = np.arange(n) / SR
    s = np.sin(2 * np.pi * f * t) + 0.45 * np.sin(2 * np.pi * 2 * f * t) + 0.2 * np.sin(2 * np.pi * 3 * f * t)
    return s * envolvente(n, 0.005, 0.45)


def organo(f, dur):
    n = int((dur + 0.15) * SR)
    t = np.arange(n) / SR
    s = sum(a * np.sin(2 * np.pi * f * k * t) for k, a in [(0.5, 0.6), (1, 1.0), (2, 0.55), (3, 0.3), (4, 0.25), (6, 0.12)])
    e = np.ones(n)
    k = int(0.02 * SR)
    e[:k] = np.linspace(0, 1, k)
    fin = int(dur * SR)
    e[fin:] = np.linspace(1, 0, n - fin)
    return s * e


def cuerdas(f, dur):
    n = int((dur + 0.2) * SR)
    t = np.arange(n) / SR
    vib = 1 + 0.004 * np.sin(2 * np.pi * 5.5 * t)
    fase = 2 * np.pi * f * np.cumsum(vib) / SR
    s = sum(np.sin(k * fase) / k for k in range(1, 8))  # casi diente de sierra
    e = np.ones(n)
    k = int(0.06 * SR)
    e[:k] = np.linspace(0, 1, k)
    fin = int(dur * SR)
    e[fin:] = np.linspace(1, 0, n - fin)
    return s * e


def pizzicato(f, dur):
    n = int(0.35 * SR)
    t = np.arange(n) / SR
    return (np.sin(2 * np.pi * f * t) + 0.5 * np.sin(2 * np.pi * 2 * f * t)) * np.exp(-t / 0.09)


def metal(f, dur):
    n = int((dur + 0.15) * SR)
    t = np.arange(n) / SR
    brillo = np.minimum(1, t / 0.08)
    s = sum((0.9 ** k) * np.sin(2 * np.pi * f * k * t) * (brillo if k > 2 else 1) for k in range(1, 9))
    e = np.ones(n)
    k = int(0.03 * SR)
    e[:k] = np.linspace(0, 1, k)
    fin = int(dur * SR)
    e[fin:] = np.linspace(1, 0, n - fin)
    return s * e


def bombo():
    n = int(0.4 * SR)
    t = np.arange(n) / SR
    f = 45 + 100 * np.exp(-t / 0.04)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.14)


def timbal(f=73.0):
    n = int(0.9 * SR)
    t = np.arange(n) / SR
    r = np.random.default_rng(3).standard_normal(n) * np.exp(-t / 0.03) * 0.3
    return (np.sin(2 * np.pi * f * t) + 0.4 * np.sin(2 * np.pi * f * 1.5 * t)) * np.exp(-t / 0.35) + r


def tarola():
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    r = np.random.default_rng(1).standard_normal(n)
    return 0.7 * r * np.exp(-t / 0.06) + 0.4 * np.sin(2 * np.pi * 185 * t) * np.exp(-t / 0.05)


def platillo():
    n = int(0.08 * SR)
    r = np.diff(np.random.default_rng(2).standard_normal(n), prepend=0)
    return r * np.exp(-np.arange(n) / SR / 0.02)


INSTRUMENTOS = {"campana": campana, "piano": piano, "organo": organo, "cuerdas": cuerdas,
                "pizz": pizzicato, "metal": metal}
TAMBORES = {"bombo": bombo, "timbal": timbal, "tarola": tarola, "platillo": platillo}


# ---------------------------------------------------------------- mezcla

class Cancion:
    def __init__(self, bpm, beats):
        self.bpm = bpm
        self.beat = 60.0 / bpm
        self.audio = np.zeros(int((beats * self.beat + 2.0) * SR))
        self.melodia = []  # (beat, duracion) de las notas que se pueden picar

    def poner(self, senal, beat, vol):
        i = int(beat * self.beat * SR)
        j = min(len(self.audio), i + len(senal))
        if i < len(self.audio):
            self.audio[i:j] += vol * senal[:j - i]

    def nota(self, instr, beat, dur, nota, vol, es_melodia=False):
        self.poner(INSTRUMENTOS[instr](midi(nota), dur * self.beat), beat, vol)
        if es_melodia:
            self.melodia.append((beat, dur))

    def tambor(self, nombre, beat, vol):
        self.poner(TAMBORES[nombre](), beat, vol)

    def guardar(self, nombre):
        a = self.audio / np.max(np.abs(self.audio)) * 0.85
        pcm = (a * 32767).astype(np.int16)
        ruta = os.path.join(CARPETA_MUSICA, nombre + ".ogg")
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "s16le", "-ar", str(SR), "-ac", "1",
                        "-i", "-", "-c:a", "libvorbis", "-q:a", "5", ruta], input=pcm.tobytes(), check=True)
        print(f"{ruta}: {len(a) / SR:.1f} s")


def acorde(c, instr, beat, dur, notas, vol):
    for n in notas:
        c.nota(instr, beat, dur, n, vol)


# ---------------------------------------------------------------- partitura

def posiciones(n, semilla, paso=150):
    """Camina por el area de ritmo: cada nota a 'paso' pixeles de la anterior, girando poco a poco
    y rebotando en las orillas (asi nunca se enciman dos notas seguidas)"""
    rng = np.random.default_rng(semilla)
    x, y = (X_MIN + X_MAX) / 2, (Y_MIN + Y_MAX) / 2
    ang = rng.uniform(0, 2 * np.pi)
    pos = []
    for _ in range(n):
        pos.append((int(x), int(y)))
        ang += rng.uniform(-0.9, 0.9)
        nx, ny = x + np.cos(ang) * paso, y + np.sin(ang) * paso
        if nx < X_MIN or nx > X_MAX:
            ang = np.pi - ang
        if ny < Y_MIN or ny > Y_MAX:
            ang = -ang
        x = min(max(x + np.cos(ang) * paso, X_MIN), X_MAX)
        y = min(max(y + np.sin(ang) * paso, Y_MIN), Y_MAX)
    return pos


def guardar_partitura(c, nombre, reglas, semilla, paso=150):
    """Elige las notas de la melodia que se van a picar.
    reglas = [(desde_beat, separacion), ...]: a partir de ese beat, ninguna nota mas cerca que 'separacion' beats
    (asi la cancion se pone mas dificil hacia el final)"""
    beats = []
    for b, _ in sorted(c.melodia):
        separacion = [s for desde, s in reglas if desde <= b][-1]
        if not beats or b - beats[-1] >= separacion - 1e-6:
            beats.append(b)
    pos = posiciones(len(beats), semilla, paso)
    ruta = os.path.join(CARPETA_PARTITURAS, nombre + ".txt")
    with open(ruta, "w", newline="\r\n") as f:
        f.write(f"bpm={c.bpm}\n")
        f.write("desfase=0\n")
        f.write(f"musica=assets/musica/{nombre}.ogg\n")
        for b, (x, y) in zip(beats, pos):
            f.write(f"{b:g} {x} {y}\n")
    print(f"{ruta}: {len(beats)} notas")
    return beats


# ---------------------------------------------------------------- 1. tutorial: Himno a la alegria

def tutorial():
    c = Cancion(96, 80)
    C, D, E, F, G = 72, 74, 76, 77, 79
    G3 = 67
    # (nota, duracion en beats). Cuatro frases de 4 compases
    frase_a = [(E, 1), (E, 1), (F, 1), (G, 1), (G, 1), (F, 1), (E, 1), (D, 1), (C, 1), (C, 1), (D, 1), (E, 1)]
    fin_1 = [(E, 1.5), (D, 0.5), (D, 2)]
    fin_2 = [(D, 1.5), (C, 0.5), (C, 2)]
    puente = [(D, 1), (D, 1), (E, 1), (C, 1), (D, 1), (E, 0.5), (F, 0.5), (E, 1), (C, 1),
              (D, 1), (E, 0.5), (F, 0.5), (E, 1), (D, 1), (C, 1), (D, 1), (G3, 2)]
    melodia = frase_a + fin_1 + frase_a + fin_2 + puente + frase_a + fin_2

    # 8 beats de entrada: el bombo cuenta y un acorde suave
    for b in range(0, 8, 2):
        c.tambor("bombo", b, 0.5)
    acorde(c, "cuerdas", 0, 8, [48, 55, 60, 64], 0.05)

    b = 8.0
    for n, d in melodia:
        c.nota("piano", b, d, n, 0.35, es_melodia=True)
        b += d

    # Acompanamiento: un acorde por compas y el bajo en los tiempos 1 y 3
    progresion = [48, 43, 48, 43, 48, 43, 48, 48, 43, 48, 43, 43, 48, 43, 48, 48]
    for k, raiz in enumerate(progresion):
        inicio = 8 + 4 * k
        terceras = [raiz + 12, raiz + 16, raiz + 19] if raiz == 48 else [raiz + 12, raiz + 16, raiz + 19]
        acorde(c, "cuerdas", inicio, 4, terceras, 0.035)
        c.nota("pizz", inicio, 1, raiz - 12, 0.5)
        c.nota("pizz", inicio + 2, 1, raiz - 5, 0.4)
        c.tambor("bombo", inicio, 0.45)
        c.tambor("tarola", inicio + 1, 0.12)
        c.tambor("tarola", inicio + 3, 0.12)
    acorde(c, "cuerdas", 72, 6, [48, 55, 60, 64, 72], 0.06)
    c.tambor("bombo", 72, 0.6)

    beats = guardar_partitura(c, "tutorial", [(0, 2.0)], semilla=7, paso=140)
    for nb in beats:  # la campanita en cada nota que hay que picar (ayuda del tutorial)
        c.nota("campana", nb, 1, 84, 0.18)
    c.guardar("tutorial")


# ---------------------------------------------------------------- 2. nivel 1: En la gruta del rey de la montana

def nivel1():
    c = Cancion(138, 120)
    B, Cs, D, E, Fs, F, C, A = 59, 61, 62, 64, 66, 65, 60, 69
    # Tema en octavos (0.5 beats). 4 compases
    tema = [(B, .5), (Cs, .5), (D, .5), (E, .5), (Fs, .5), (D, .5), (Fs, 1),
            (F, .5), (Cs, .5), (F, 1), (E, .5), (C, .5), (E, 1),
            (B, .5), (Cs, .5), (D, .5), (E, .5), (Fs, .5), (D, .5), (Fs, .5), (B + 12, .5),
            (A, .5), (Fs, .5), (D, .5), (Fs, .5), (A, 2)]

    # Entrada: timbal suave
    for b in range(0, 8, 2):
        c.tambor("timbal", b, 0.4)

    # 6 veces el tema; cada vez mas fuerte y mas instrumentos (como en la obra, que va creciendo)
    vueltas = [("pizz", -12, 0.45), ("pizz", 0, 0.45), ("cuerdas", 0, 0.12),
               ("cuerdas", 12, 0.12), ("metal", 0, 0.10), ("metal", 12, 0.10)]
    inicio = 8
    for v, (instr, octava, vol) in enumerate(vueltas):
        b = inicio
        for n, d in tema:
            c.nota(instr, b, d * 0.9, n + octava, vol, es_melodia=True)
            if v >= 4:
                c.nota("cuerdas", b, d * 0.9, n + octava - 12, 0.06)
            b += d
        # Bajo marcando cada beat: si y fa sostenido
        for k in range(16):
            nota_bajo = 35 if k % 2 == 0 else 42
            c.nota("pizz", inicio + k, 0.5, nota_bajo, 0.35 + 0.05 * v)
            if v >= 2:
                c.tambor("bombo", inicio + k, 0.25 + 0.08 * v if k % 2 == 0 else 0.15)
            if v >= 3 and k % 2 == 1:
                c.tambor("tarola", inicio + k, 0.2 + 0.05 * v)
            if v >= 4:
                c.tambor("platillo", inicio + k + 0.5, 0.15)
        inicio += 16

    # Final: tres golpes fuertes
    for k, b in enumerate([inicio, inicio + 1, inicio + 2]):
        acorde(c, "metal", b, 0.8 if k < 2 else 3, [47, 54, 59, 62], 0.1)
        c.tambor("timbal", b, 0.8)
        c.tambor("bombo", b, 0.7)

    guardar_partitura(c, "nivel1", [(0, 2.0), (40, 1.0)], semilla=21)  #las primeras 2 vueltas mas tranquilas
    c.guardar("nivel1")


# ---------------------------------------------------------------- 3. nivel 2: Tocata y fuga en re menor

def nivel2():
    c = Cancion(112, 116)
    A5, G5, F5, E5, D5, Cs5 = 81, 79, 77, 76, 74, 73

    # 4 beats de entrada (las notas necesitan tiempo para aparecer antes de su golpe)
    c.tambor("timbal", 0, 0.5)
    c.tambor("timbal", 2, 0.5)

    # Introduccion: la frase famosa tres veces, cada una una octava mas abajo
    b = 4.0
    for oct_ in (0, -12, -24):
        c.nota("organo", b, 0.25, A5 + oct_, 0.25, es_melodia=True)
        c.nota("organo", b + 0.25, 0.25, G5 + oct_, 0.25)
        c.nota("organo", b + 0.5, 1.5, A5 + oct_, 0.25)
        b += 3
        for k, n in enumerate([G5, F5, E5, D5, Cs5]):
            c.nota("organo", b + k * 0.5, 0.5, n + oct_, 0.25, es_melodia=(k in (0, 4)))
        c.nota("organo", b + 2.5, 2.5, D5 + oct_, 0.25, es_melodia=True)
        b += 6
    # El acorde disminuido que sube y el re menor con el pedal grave
    for k, n in enumerate([49, 52, 55, 58, 61, 64]):
        c.nota("organo", b + k * 0.25, 4 - k * 0.25, n, 0.12)
    c.nota("organo", b, 6, 26, 0.3)
    b += 4
    acorde(c, "organo", b, 4, [38, 50, 53, 57, 62], 0.14)
    c.tambor("timbal", b, 0.9)
    c.nota("organo", b, 4, 50, 0.0, es_melodia=True)
    b += 4

    # Parte rapida (original, al estilo de una tocata): arpegios en dieciseisavos sobre acordes de re menor
    progresion = [(50, [62, 65, 69, 74]), (55, [62, 67, 70, 74]), (57, [61, 64, 67, 73]), (50, [62, 65, 69, 74]),
                  (46, [62, 65, 70, 74]), (55, [62, 67, 70, 74]), (57, [61, 64, 69, 73]), (50, [62, 65, 69, 74])]
    for vuelta in range(2):
        for raiz, notas in progresion:
            for compas_beat in range(4):
                nb = b + compas_beat
                patron = [notas[0], notas[2], notas[1], notas[3]] if compas_beat % 2 == 0 else [notas[3], notas[1], notas[2], notas[0]]
                for k, n in enumerate(patron):
                    c.nota("organo", nb + k * 0.25, 0.25, n + 12 * vuelta, 0.14, es_melodia=(k == 0 or (vuelta == 1 and k == 2)))
                c.tambor("bombo", nb, 0.5 if compas_beat % 2 == 0 else 0.3)
                if compas_beat % 2 == 1:
                    c.tambor("tarola", nb, 0.35)
                c.tambor("platillo", nb + 0.5, 0.12)
            c.nota("organo", b, 4, raiz - 12, 0.25)
            c.nota("cuerdas", b, 4, raiz, 0.07)
            if vuelta == 1:
                c.tambor("timbal", b, 0.6)
            b += 4

    # Final en re menor
    acorde(c, "organo", b, 6, [26, 38, 50, 53, 57, 62, 74], 0.13)
    c.tambor("timbal", b, 1.0)
    c.tambor("bombo", b, 0.8)

    guardar_partitura(c, "nivel2", [(0, 1.0)], semilla=33, paso=190)  #saltos mas grandes
    c.guardar("nivel2")


if __name__ == "__main__":
    os.makedirs(CARPETA_MUSICA, exist_ok=True)
    os.makedirs(CARPETA_PARTITURAS, exist_ok=True)
    tutorial()
    nivel1()
    nivel2()
