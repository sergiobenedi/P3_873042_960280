
# Notas para la memoria — Práctica 3 (Diseño de una plataforma independiente)

Autores: Sergio Benedi (NIP 873042), Pablo Gimeno (NIP 960280)
Entrega: pendiente (demostración en placa; confirmar fecha en Moodle).
ZIP: `p3_873042-Benedi_de_Arce_960280-Gimeno_Hernandez.zip` (memoria en PDF + código fuente).
Plan de la práctica: [PRACTICA3.md](PRACTICA3.md).

> Este fichero NO es la memoria. Es el cuaderno de sesiones: cada vez que se pida "apúntalo",
> se añade una entrada nueva al final de §2 con la plantilla de §3 y una fila en §1.
> Etiquetas = apartado de la memoria (Anexo I del guion) donde se usará cada nota:
> `[RES]` Resumen ejecutivo · `[EST]` Estructura del proyecto · `[LCD]` LCD, DMA y pantallas del juego ·
> `[TSP]` Pantalla táctil y zoom · `[CAL]` Calibración del táctil · `[FLASH]` Carga en RAM desde la flash ·
> `[MED]` Medidas (tiempos, profiling, rebotes) · `[PROB]` Problemas y soluciones · `[COD]` Código fuente ·
> `[CONC]` Conclusiones.

---

## 1. Registro de horas

| Fecha | Quién | Horas | Pasos | Qué |
|-------|-------|-------|-------|-----|
| 2026-11-30 | Sergio | ? | 2-5 | Revisión de `lcd.c`/`tp.c`, DMA sin espera activa, 8led a 0..7, cola de eventos y `pantalla.c` |

---

## 2. Sesiones

<!-- Añadir aquí cada sesión con la plantilla de §3, la más reciente al final. -->

### 2026-11-30 — Revisión del material, DMA sin espera activa e interfaz con eventos (Pasos 2-5)

**Quién / dónde:** Sergio · casa (sin placa)

**Hecho:**
- Paso 2: proyecto importado en Eclipse y compilado.
- Paso 3: revisión de `lcd.c` (profesorado) y `tp.c` (fabricante, `S3CEV40/TouchScreen_Test`). Lista de fallos en PRACTICA3.md §2.4.
- Paso 4: el 8led pasa de 1-8 a 0..7, igual que el LCD.
- Paso 5 (A1 y diseño de la interfaz): las RSI solo encolan eventos y el programa principal los atiende. Repintado de la pantalla entera por DMA sin espera activa. Pantalla inicial, tablero, selección con botones, parpadeo de la ficha, tiempo de partida, profiling y pantalla final con «jugar de nuevo».
- Compila y enlaza con el toolchain de Eclipse. **Sin probar en placa.**

**Ficheros tocados:** `cola.c/.h` (nuevo: cola de eventos), `pantalla.c/.h` (nuevo: bucle de eventos y dibujo), `lcd.c/.h` (sin espera activa, `rNCACHBE1` corregido, `Lcd_Draw_Circle`, fuera `Lcd_Test`), `entrada.c/.h` (0..7, la llama Main, valida la jugada, `entrada_seleccion`), `reversi8_2026.c/.h` (espera la jugada en `pantalla_esperar_jugada`, `reversi8_jugada_valida`, pase automático), `button.c` y `timer.c` (encolan en vez de llamar a `entrada`), `lista.c` (deshabilita IRQ al escribir), `eventos.h` (ids nuevos), `main.c` (inicio → partida → fin sin fin).

**Datos / medidas** `[MED]`:
- Tamaño del programa P2 + LCD sin integrar (`.map`): acaba en `0x0C007598` (~30 KB). Con la interfaz integrada: 36.604 B de `.text`, 108 B de `.data` y 480 B de `.bss`. Muy lejos de los frame buffers (`0x0C300000`) y de la pila de depuración (`0x0C7FE000`).
- Frame buffers: 38.400 B cada uno (320 × 240 × 4 bits), activo en `0x0C300000` y virtual justo detrás.

**Decisiones de diseño** `[LCD]`:
- **Las RSI solo encolan** (`EV_PULSACION`, `EV_SUELTA`, `EV_TECLA`, `EV_TIMER1`, `EV_LCD_FIN`) y todo lo demás corre en el programa principal. La máquina de entrada de la P2 pasa a ejecutarse en un único contexto, sin carreras. Además, cumple al pie de la letra lo que pide el guion: que la RSI del DMA «inserte un evento».
- **Cola sin exclusión mutua:** hay un solo productor (las RSI, que no se anidan) y un solo consumidor (Main). El índice `escribir` solo lo tocan las RSI y `leer` solo Main.
- **DMA (A1):** con una transferencia en curso no se pinta ni se lanza otra. Lo que pide repintar solo marca la pantalla como sucia y se pinta al llegar `EV_LCD_FIN`. No se pierde información porque se pinta desde el estado del juego, no desde una lista de cambios.
- **Repintado de la pantalla entera** cada vez, sin repintados parciales: más simple y sin riesgo de que quede basura.
- **Profiling (A7):** cada vuelta del bucle de espera sin trabajo cuenta como espera. Cálculo = tiempo de partida − espera, así que incluye IA, volteos, validación y pintar.
- **`reversi8` casi intacto:** solo cambia la espera de la jugada (ahora `pantalla_esperar_jugada`), la validación y el pase automático.
- **Fichas como círculos** con una primitiva genérica nueva en `lcd.c` (`Lcd_Draw_Circle`). Lo específico del juego queda en `pantalla.c` (A2).

**Problemas y solución** `[PROB]`:
- Problema: el material trae la espera activa `while(ucZdma0Done)` en `Lcd_Dma_Trans` → Solución: la RSI encola `EV_LCD_FIN` y el bucle principal no pinta hasta recibirlo.
- Problema: `rNCACHBE1` tenía el inicio y el fin al revés para la disposición de `lcd.h` (el buffer activo va antes que el virtual), así que la zona no cacheable quedaba vacía → Solución: va del buffer activo al final del virtual, redondeado a 4 KB.
- Problema: `tp.c` del fabricante hace esperas activas, retardos y `Uart_Printf` dentro de la RSI, enmascara el resto de interrupciones y en Y usa `Xmin` en vez de `Ymin` → Solución: no se copia; el táctil se escribirá con antirrebotes por timer (pasos 8-9).
- Problema: `Lcd_Init` y el táctil escriben los dos en `rPDATE` (puerto E) → Solución: inicializar el táctil después del LCD.
- Problema: `guardar_eventos` no era reentrante y ahora la llama también Main → Solución: deshabilita las IRQ (bit I del CPSR, Main corre en modo SVC) mientras escribe.
- Problema: al validar la jugada, una partida en la que el humano no tiene jugada se quedaría colgada → Solución: el humano pasa turno automáticamente y la partida acaba cuando ninguno puede mover.
- Problema: `Lcd_DspAscII8x16` corta la cadena en el primer carácter ≥ 161 (ñ, tildes) → Solución: textos del LCD solo en ASCII.

**Para la memoria:**
- `[EST]` Arquitectura dirigida por eventos: RSI → cola → `pantalla.c` → `entrada.c` / `reversi8`. Diagrama en PRACTICA3.md §4.1.
- `[LCD]` Doble buffer (virtual y activo) con copia por ZDMA0. Nunca se pinta con un DMA en curso; el repintado pendiente se marca con un flag.
- `[MED]` Método de profiling: tiempo de partida − tiempo esperando eventos.
- `[PROB]` Fallos del material del fabricante (PRACTICA3.md §2.4) y cómo se han resuelto.
- `[COD]` Código nuevo de la P3: `cola.c`, `pantalla.c`, `Lcd_Draw_Circle`, `reversi8_jugada_valida`, `entrada_seleccion`.

**Pendiente para la próxima sesión:**
- [ ] Paso 6: estudiar el arranque desde la flash (B1-B5).
- [ ] Paso 7 (laboratorio): probar en placa la pantalla inicial, el tablero, la selección, el parpadeo, el tiempo, el profiling y el fin jugando con botones. Ajustar posiciones si hace falta.
- [ ] Comprobar en placa que el 8led enseña 0 en la primera pulsación del botón izquierdo y que la jugada cae en la casilla elegida.
- [ ] En Eclipse, refrescar el proyecto (F5) para que vea `cola.c` y `pantalla.c`.
- [ ] Leer `P6_ARM.pdf`.

---

## 3. Plantilla de sesión (copiar, no rellenar aquí)

```markdown
### AAAA-MM-DD — <título corto> (Paso N)

**Quién / dónde:** Sergio y Pablo · laboratorio (placa nº __) | casa (emulador)

**Hecho:**
- ...

**Ficheros tocados:** `fichero.c` (qué), ...

**Datos / medidas** `[MED]`:
- ... (valor, unidad, placa, cuántas repeticiones)

**Decisiones de diseño** `[LCD]`/`[TSP]`/`[FLASH]`:
- ... y por qué

**Problemas y solución** `[PROB]`:
- Problema: ... → Solución: ...

**Para la memoria:**
- `[ETIQUETA]` frase o idea que irá en la memoria

**Pendiente para la próxima sesión:**
- [ ] ...
```
