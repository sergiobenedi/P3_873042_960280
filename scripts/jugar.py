"""Juega una partida entera de Reversi en la placa por GDB: el script negras (2), la placa blancas (1).

Antes: OpenOCD arrancado, programa cargado y en la pantalla inicial o final, y ningun otro GDB
conectado (cerrar el debug de Eclipse). Uso: python scripts/jugar.py
El tiempo de "Calculo" del LCD no vale: incluye las paradas del depurador.
"""
import os, re, subprocess, sys, time

ELF = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Placa", "P3_873042_960280.elf")
DIRS = [(-1,0),(-1,1),(0,1),(1,1),(1,0),(1,-1),(0,-1),(-1,-1)]
PESOS = [[100,-20,10,5],[-20,-40,-2,-2],[10,-2,5,1],[5,-2,1,1]]

def voltea(t, f, c, yo):
    if t[f][c]: return []
    res = []
    for df, dc in DIRS:
        i, j, linea = f+df, c+dc, []
        while 0 <= i < 8 and 0 <= j < 8 and t[i][j] == 3-yo:
            linea.append((i, j)); i += df; j += dc
        if linea and 0 <= i < 8 and 0 <= j < 8 and t[i][j] == yo:
            res += linea
    return res

def jugadas(t, yo):
    return [(f, c) for f in range(8) for c in range(8) if voltea(t, f, c, yo)]

def poner(t, m, yo):
    n = [r[:] for r in t]
    for i, j in voltea(t, *m, yo) + [m]: n[i][j] = yo
    return n

def valor(t):  # desde negras: esquinas y movilidad
    p = sum(PESOS[min(f,7-f)][min(c,7-c)] * (0 if not t[f][c] else 1 if t[f][c] == 2 else -1)
            for f in range(8) for c in range(8))
    return p + 8 * (len(jugadas(t, 2)) - len(jugadas(t, 1)))

def alfabeta(t, yo, d, a, b):
    ms = jugadas(t, yo)
    if not ms and not jugadas(t, 3-yo):
        dif = sum(r.count(2) - r.count(1) for r in t)
        return 10000 * dif
    if d == 0: return valor(t)
    if not ms: return alfabeta(t, 3-yo, d-1, a, b)
    for m in ms:
        v = alfabeta(poner(t, m, yo), 3-yo, d-1, a, b)
        if yo == 2: a = max(a, v)
        else: b = min(b, v)
        if a >= b: break
    return a if yo == 2 else b

def gdb(cmds):
    args = ["arm-none-eabi-gdb", "-batch", ELF, "-ex", "target remote localhost:3333"]
    for x in cmds + ["tbreak pantalla_esperar_jugada", "tbreak pantalla_fin", "continue",
                     "x/64xb &'reversi8_2026.c'::tablero", "monitor resume", "disconnect"]:
        args += ["-ex", x]
    out = subprocess.run(args, capture_output=True, text=True, timeout=40)
    txt = out.stdout + out.stderr
    vals = [int(v, 16) for l in txt.splitlines() if re.match(r"0x[0-9a-f]+ <", l)
            for v in re.findall(r"0x([0-9a-f]{2})\b", l.split(":", 1)[1])]
    paro = re.findall(r"Temporary breakpoint \d+, (pantalla_\w+)", txt)
    if len(vals) != 64 or not paro:
        sys.exit("GDB no ha llegado al siguiente turno:\n" + txt)
    return [vals[i:i+8] for i in range(0, 64, 8)], paro[-1]

def evento(boton):  # EV_PULSACION = 11 en la cola de eventos
    return ["set var 'cola.c'::ids['cola.c'::escribir] = 11",
            f"set var 'cola.c'::datos['cola.c'::escribir] = {boton}",
            "set var 'cola.c'::escribir = ('cola.c'::escribir + 1) % 32"]

def dibujar(t):
    print("  0 1 2 3 4 5 6 7")
    for f, r in enumerate(t):
        print(f, " ".join(".BN"[v] for v in r))
    print(f"Negras {sum(r.count(2) for r in t)}  Blancas {sum(r.count(1) for r in t)}", flush=True)

t, paro = gdb(evento(1))  # pulsa en la pantalla inicial o en la final
turno = 0
dibujar(t)
while paro == "pantalla_esperar_jugada":
    time.sleep(4)  # para que se vea la respuesta de la placa
    turno += 1
    legales = jugadas(t, 2)
    if not legales:  # BUG del juego: acepta casillas junto a una negra aunque no volteen
        legales = [(f, c) for f in range(8) for c in range(8) if not t[f][c] and any(
            0 <= f+i < 8 and 0 <= c+j < 8 and t[f+i][c+j] == 2 for i, j in DIRS)]
        print("(sin jugada legal: el programa pide una igualmente)")
    m = max(legales, key=lambda m: alfabeta(poner(t, m, 2), 1, 3, -10**9, 10**9))
    print(f"\nTurno {turno}: juego fila {m[0]}, columna {m[1]}", flush=True)
    # estado COLUMNA con la casilla elegida y boton derecho: entrada.c confirma y parpadea 3 s
    t, paro = gdb([f"set var 'entrada.c'::fila_elegida = {m[0]}", f"set var 'entrada.c'::n = {m[1]}",
                   "set var 'entrada.c'::estado = 2"] + evento(1))
    assert t[m[0]][m[1]] != 0, "la jugada no se ha puesto"
    dibujar(t)
print("\nFIN DE LA PARTIDA")
