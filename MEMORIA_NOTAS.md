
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
| 2026-11-30 | Sergio y Pablo | 2 (9:00-11:00) | 2-5 | Revisión de `lcd.c`/`tp.c`, DMA sin espera activa, 8led a 0..7, cola de eventos y `pantalla.c` |
| 2026-12-01 | Sergio y Pablo | 2 (9:00-11:00) | 3, 6, 13 | Línea de comandos, teclado sin antirrebotes, `P6_ARM.pdf` leído, marcador y turno (M3), tiempos del panel, `jugar.py`, arranque desde flash (B2-B6) |
| 2026-12-02 | Sergio | 2 (9:00-11:00) | 6, 8, 9, 11, 12 | Arranque desde flash comprobado con gdb (B7), pantalla táctil (lectura, antirrebotes y calibración de 5 puntos), zoom y jugada con el dedo, y flash regrabada con la versión nueva |
| 2026-12-14 | Sergio | 2 (9:00-11:00) | 7, 8, 10 | Placa 4; repaso en placa solo con Eclipse (pasos 7 y 10 hechos); arreglado el enlazado de Eclipse; pantalla de comprobación de la calibración (M9), error del centro y 2 toques por cruz tras medir 15 toques en la placa; mejoras M1, M2 y M4 (aviso de turno pasado, jugadas válidas y última jugada de la máquina), arreglo de `patron_volteo_arm`, M10, y M5-M8 (cuenta atrás en el 8led, estadísticas finales, modo IDLE y recalibrar en partida) |

---

## 2. Sesiones

<!-- Añadir aquí cada sesión con la plantilla de §3, la más reciente al final. -->

### 2026-11-30 — Revisión del material, DMA sin espera activa e interfaz con eventos (Pasos 2-5)

**Quién / dónde:** Sergio y Pablo · de 9:00 a 11:00 (2 h) · casa (sin placa)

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
- [x] Leer `P6_ARM.pdf`.

### 2026-12-01 — Marcador y turno, tiempos del panel, teclado sin antirrebotes y estudio de la flash (Pasos 3, 6 y 13)

**Quién / dónde:** Sergio y Pablo · de 9:00 a 11:00 (2 h) · (lugar por confirmar)

**Hecho:**
- Documentado cómo compilar, lanzar openOCD y depurar sin Eclipse (`CLAUDE.md` / `README.md`); a la carga con gdb se añade `flushregs`.
- El teclado matricial (opcional) deja de pasar por la máquina antirrebotes: se escanea en la RSI de EINT1.
- Paso 3 cerrado: `P6_ARM.pdf` leído.
- M3: marcador (fichas negras y blancas) y turno en el panel derecho.
- Tiempo de partida en formato mm:ss.
- Corregido «Calculo»: ya no crece mientras el usuario piensa.
- Compila. **Sin probar en placa** el panel nuevo ni los tiempos.
- Script `scripts/jugar.py`: juega una partida entera en la placa por GDB (lee el tablero y mete la jugada en la cola de eventos).
- Paso 6: página de estudio `docs/arranque_flash.html` (arranque paso a paso, qué copiar del ejemplo, preguntas y pruebas).
- Corregida la documentación: el ejemplo de «copiar de flash a RAM» usa `ram_ice.ld`, no `flash.ld`.
- Descargado de Moodle el ejemplo de flash con `backup_flash.bin` (`04_practica3/Flash-20261201/`).
- B2-B5 implementados en `common/44binit.asm`: configuración de memoria con `SMRDATA` leído de la flash, copia a RAM y salto; si ya se ejecuta en RAM se salta todo. Compila y se genera el `.bin`. Capturas en `docs/capturas/`.
- En placa: cargado en RAM con gdb y, después, **grabado en la flash** (B6, `Verified OK`). Al apagar y encender sin JTAG **arranca y funciona**. Falta ver el arranque con gdb (B7).

**Ficheros tocados:** `button.c/.h` y `teclado.h` (teclado en la RSI de EINT1, fuera `BOTON_TECLADO`), `pantalla.c` (`reloj8x16`, `contar_fichas`, panel con marcador y turno, nuevo cálculo del profiling), `scripts/jugar.py` (nuevo), `docs/arranque_flash.html` (nuevo), `docs/capturas/` (nuevo), `common/44binit.asm` (arranque desde flash), `CLAUDE.md`, `README.md`, `PRACTICA3.md`, `MEMORIA_NOTAS.md`.

**Datos / medidas** `[MED]`:
- Tamaño del programa: 37.340 B de `.text`, 108 B de `.data` y 480 B de `.bss`.
- Con el arranque desde flash: 37.396 B de `.text` (`.data` y `.bss` igual); binario de 37.508 B (`Image_RW_Limit` = `0x0C009284`); `SMRDATA` en el desplazamiento `0x70C` y `EnRAM` en `0x0C0004C0`.
- Grabación de la flash (SST, `0x00bf 0x2782`): 40.960 B escritos en 1,46 s (27,4 KiB/s); 37.508 B verificados en 0,12 s. Carga en RAM por JTAG: 37.504 B a 98 KB/s. Una vez cada una.

**Decisiones de diseño** `[LCD]`:
- **Teclado sin antirrebotes:** una tecla repetida por un rebote no cambia nada en `entrada_tecla` (fija el mismo valor; OK sin valor o NO otra vez no hacen nada). La máquina del timer0 queda solo para los pulsadores.
- **Profiling (A7):** en vez de restar la espera al tiempo total, se acumula el tiempo de las vueltas de `atender` que trabajan (un evento o un repintado por un cambio), más lo que calcula `reversi8` entre esperas y tras la última jugada. El repintado que solo avanza el reloj no cuenta.
- **Turno:** en pantalla es siempre el del humano, porque la máquina responde en el acto. Verlo cambiar exigiría una pausa con temporizador antes de su jugada (no se ha hecho).

**Problemas y solución** `[PROB]`:
- Problema: «Calculo» subía cada segundo sin tocar nada, porque cada avance del reloj redibujaba la pantalla entera y ese tiempo contaba como cálculo → Solución: ese repintado se excluye del profiling.
- Problema: openOCD fallaba con `unable to claim usb device` → ya había otro openOCD abierto desde Eclipse ocupando el JTAG → Solución: usar ese o cerrarlo antes de abrir otro.

**Estudio del arranque desde la flash** `[FLASH]`:
- Nuestro `ld_script.ld` equivale a `ram_ice.ld`: no hay que cambiarlo. Los 13 valores de `SMRDATA` coinciden con los que configura openOCD en `reset init`.
- Del ejemplo solo se cogen la configuración de memoria, la copia a RAM y el salto. Su borrado de `.bss` está mal (usa `Image_ZI_Base` por `Image_ZI_Limit`); el nuestro está bien.
- Riesgo (sin probar): depurando en RAM, el código del ejemplo leería `SMRDATA` y el programa de la flash. Remedio: saltarse esa parte si `pc` ya está en `0x0C……`.
- Para probar el arranque desde flash: `monitor reset halt`, no `reset init` (que ya configura la memoria y ocultaría fallos).

**Para la memoria:**
- `[MED]` Qué entra en el profiling: IA, volteos, validación y repintados por cambios en la partida; no la espera del usuario ni el repintado del reloj.
- `[LCD]` Panel derecho: tiempo (mm:ss), cálculo (ms), marcador y turno.

**Pendiente para la próxima sesión:**
- [x] Flash: comprobar el arranque con gdb (B7), hecho el 02/12.
- [ ] Flash: restaurar `backup_flash.bin` tras la demo (B8).
- [ ] Paso 7 (laboratorio): probar en placa lo del 30/11 y además el panel (posiciones, mm:ss, marcador, turno) y los valores de «Calculo».
- [ ] Probar en placa el teclado sin antirrebotes.

### 2026-12-02 — Arranque desde la flash, pantalla táctil con calibración y zoom (Pasos 6, 8, 9, 11 y 12)

**Quién / dónde:** Sergio (solo, sin Pablo) · de 9:00 a 11:00 (2 h) · con la placa conectada por JTAG (lugar por confirmar)

**Hecho:**
- B7: con `monitor reset halt` el `pc` vale `0x0` (flash); un breakpoint hardware en `EnRAM` salta en `0x0C0004C0` (ya en RAM) y después se llega a `Main`.
- Con eso quedan hechos los pasos 6 y 12 (B1-B7). Falta B8: restaurar `backup_flash.bin` tras la demo.
- Paso 8, táctil (A5), por subpasos y aprobando cada uno: interfaz y `EV_TOQUE`; inicialización de EINT2, ADC y puerto E sin pisar el resto de interrupciones; lectura por máquina de estados con el timer4 (sin esperas activas); calibración de 5 puntos con conversión a píxeles.
- `pantalla.c`: modo de calibración con 5 cruces al arrancar; al acabar pasa a la pantalla inicial. Un botón la omite (se juega solo con botones y el táctil queda desactivado).
- Paso 9 (A5, A6) y paso 11 (A9): zoom por cuadrantes, elegir casilla tocando, casilla no válida, cancelar el parpadeo tocando y mezclar botones y táctil. Todo probado en placa.
- Prueba de la lectura con gdb (breakpoint condicional en `cola_encolar` para `EV_TOQUE`): X, Y, `fallos` y `estado` leídos con la placa. Prueba de la calibración en el PC (`scripts/test_tp.c`).
- Flash regrabada con la versión nueva (`Verified OK`).

**Ficheros tocados:** `tp.c/.h` (nuevo: táctil y calibración), `eventos.h` (`EV_TOQUE`), `pantalla.c` (calibración, zoom, toques en partida, guarda de 0,5 s), `entrada.c/.h` (`entrada_proponer`, `entrada_cancelar`), `scripts/test_tp.c` (nuevo), `docs/capturas/` (captura nueva), `PRACTICA3.md`, `CLAUDE.md`, `README.md` (estado), `MEMORIA_NOTAS.md`.

**Datos / medidas** `[FLASH]`:
- `compare-sections` en `EnRAM`: `.text` (`0x0C000000`-`0x0C007AA8`), `.data` (`…7AA8`-`…7B14`) y `.rodata` (`…7B18`-`…9284`) coinciden con el `.elf`: la copia ROM → RAM es exacta.
- Registros del controlador de memoria (`0x01C80000`-`0x01C80030`) = los 13 valores de `SMRDATA`, sin que `reset init` haya configurado nada.

**Datos / medidas** `[MED]` (táctil):
- Lecturas crudas del ADC (10 bits) tocando «las esquinas» con el dedo y sin marcas en pantalla (poco precisas): arriba izquierda (304, 703), arriba derecha (703, 712), abajo izquierda (128, 172), abajo derecha (698, 128), centro (372, 432). La Y está invertida (cuenta alta = arriba) y el recorrido es de unas 480 cuentas en X y 560 en Y. `fallos` = 0.
- Con esos datos la calibración habría rechazado el centro (unos 50 px de error en X): los toques sin cruz no eran fiables. Con las cruces calibra bien.
- Tamaño del programa tras el paso 8: 42.028 B de `.text`, 108 de `.data`, 584 de `.bss`; tras el paso 9: 43.684 B de `.text`, 112 de `.data`, 584 de `.bss`.
- Flash regrabada: 43.796 B verificados en 0,125 s (341 KiB/s).
- Tiempos del antirrebotes del táctil **provisionales**, sin medir: rebote al tocar 20 ms, sondeo de suelta 20 ms, rebote al soltar 50 ms, 1 ms entre pasos de la medida y 5 muestras por eje. Calibración: el centro debe caer a 12 px de su cruz y los bordes de cada eje separarse al menos 100 cuentas.

**Decisiones de diseño** `[TSP]`/`[CAL]`:
- **La RSI de EINT2 solo enmascara EINT2 y programa un timer.** Todo lo demás son pasos de un solo disparo del timer4: rebote al tocar, medir X, medir Y, comprobar que el dedo sigue, sondear hasta que suelte y rebote al soltar. Nunca hay espera activa: una conversión del ADC se lanza en un paso y se recoge en el siguiente. Si no termina en 10 pasos se abandona el toque y se cuenta en `fallos`.
- **Timer4 propio:** los timers 4 y 5 tienen su propio preescalado, así que no se tocan los demás. El timer0 es de los botones, el 1 de la entrada y el 2 de las marcas de tiempo.
- **Puerto E:** solo se escribe el nibble alto (PE4-PE7, las placas del táctil), nunca el registro entero, porque PE0-PE3 no son del táctil. `tp_init` va después de `Lcd_Init`, que borra esos bits.
- **Calibración de 5 puntos:** 4 esquinas y el centro, cruces a 20 px de los bordes. La lectura de cada borde es el promedio de las dos esquinas de ese lado y cada eje es una recta con enteros (no hay `float` en el ARM7); vale con un eje invertido y recorta a la pantalla. El centro valida la recta (12 px de tolerancia).
- **Cuándo se calibra:** siempre al arrancar o resetear, y solo ahí; no se guarda. Un botón la omite y se juega solo con botones.
- **Guarda de 0,5 s** tras cada cambio de pantalla, de cruz o toque aceptado: se ignora lo que llegue, para que el rebote del dedo o del botón que acaba de actuar no cuente como una orden nueva.
- **Zoom:** el tablero se ve entero (celdas de 28 px) o un cuadrante de 4×4 (56 px) en el mismo hueco, así que el panel de la derecha no cambia. En el zoom, tocar una casilla llama a `entrada_proponer` (válida: parpadea 3 s; no válida: vuelve a pedir) y sale del zoom; tocar fuera o pulsar un botón también sale. Parpadeando, un toque llama a `entrada_cancelar`.

**Problemas y solución** `[PROB]`:
- Problema: el botón de reset arranca desde la flash, y ahí seguía la versión anterior (sin calibración); lo que se carga con gdb va a la RAM y se pierde al resetear → Solución: regrabar la flash (B6) con la versión nueva. Hay que repetirlo cada vez que se quiera que el reset use código nuevo.
- Problema: tocar «las esquinas» sin marcas da lecturas incoherentes (la X de la izquierda difiere 176 cuentas entre arriba y abajo y el centro queda lejos de cualquier punto medio) → Solución: calibrar con cruces dibujadas en pantalla.
- Problema: tras calibrar o pulsar un botón, el juego saltaba directo a la partida sin esperar → Solución: guarda de 0,5 s tras cada cambio de pantalla. La causa exacta (rebote del dedo o del botón) no se llegó a medir; con la guarda funciona.
- Problema: `LCD_PutPixel` no recorta y una cruz cerca del borde escribía fuera del buffer → Solución: la cruz se recorta a la pantalla antes de dibujarla.
- Problema: con el fichero nuevo `tp.c` el makefile de Eclipse no lo conocía → Solución: añadir `tp.c` a mano en `Placa/subdir.mk` para enlazar; Eclipse lo regenera al compilar.

**Para la memoria:**
- `[TSP]` Lectura del táctil sin esperas activas: RSI mínima + máquina de estados con un timer de un disparo (diagrama: rebote → X → Y → confirmar → sondeo → rebote).
- `[CAL]` Método de calibración: 5 cruces (4 esquinas y centro), recta por eje con los promedios de cada lado, el centro valida con 12 px de tolerancia. Datos crudos de la placa (ver `[MED]`). Prueba en el PC con una placa simulada (`scripts/test_tp.c`).
- `[TSP]` Zoom por cuadrantes y jugada con el dedo, reutilizando la confirmación de los botones (`entrada_proponer` / `entrada_cancelar`).
- `[PROB]` Reset desde la flash frente a carga en RAM, y calibración sin marcas.
- `[FLASH]` Arranque en `0x0`: `ResetHandler` desactiva el watchdog y las interrupciones, programa reloj y controlador de memoria (`SMRDATA` se lee de la flash restando `0x0C000000`), copia la imagen de la flash a `0x0C000000` y salta a `EnRAM` con `ldr pc,=EnRAM`. Si ya se ejecuta en RAM (depurando) se salta todo eso.
- `[FLASH]` Comprobación: `monitor reset halt` (no `reset init`, que ya configura la memoria), breakpoint hardware en `EnRAM`, `compare-sections` y volcado de los registros del controlador. Capturas en `docs/capturas/`.

**Pendiente para la próxima sesión:**
- [ ] Restaurar `backup_flash.bin` tras la demo (B8).
- [ ] Paso 7 y 10 (laboratorio): repasar en placa el panel, los tiempos de partida y de cálculo, el fin de partida y el teclado (ver 01/12).
- [ ] Medir los rebotes del táctil (`TRP_MS`, `ENCUESTA_MS`, `TRD_MS` de `tp.c`) si se quieren datos para la memoria.
- [ ] Mejoras opcionales M1-M8 (PRACTICA3.md §1.C), cuando lo obligatorio esté repasado.
- [ ] Memoria (Anexo I), ZIP y demo.
- [x] Pasos 8-9: pantalla táctil, calibración y zoom (hecho el 02/12).

### 2026-12-14 — Repaso en placa 4, comprobación de la calibración y 2 toques por cruz (Pasos 7, 8 y 10)

**Quién / dónde:** Sergio (solo) · de 9:00 a 11:00 (2 h) · placa 4 (la anterior fallaba y se cambió)

**Hecho:**
- Repaso en placa usando solo Eclipse (herramienta externa `OpenOCD_P3` y depuración `HW_P3_873042_960280`): compilar, lanzar OpenOCD, cargar en RAM y ejecutar. En esta placa no hace falta grabar la flash para el repaso.
- Pasos 7 y 10 (pantalla inicial, tablero, panel con tiempo, cálculo y marcador, fin de partida) **comprobados en placa: funcionan**. El teclado no se anotó aparte.
- Al compilar en Eclipse falló el enlazado (ver `[PROB]`); arreglado excluyendo `scripts` del build.
- M9: pantalla de comprobación tras calibrar (las 5 cruces, una marca por cada toque y recuadros Repetir y Seguir). Si la calibración no cuadra, dice a cuántos px quedó el centro (`tp_calibrar_error`).
- En esta placa la calibración salía peor (a veces «no cuadra»). Se midió con gdb sin breakpoints (ver `[MED]`) y se cambió a 2 toques por cruz (`TP_TOQUES`), que se promedian. La mejora se nota; el usuario lo da por bueno: la placa es peor que la anterior y hay zonas que van peor que otras.
- Mejoras M1, M2 y M4 (**probadas en placa**, funcionan; el aviso de M1 solo sale si alguien pasa turno): M1 aviso en el panel «Pasas turno» / «Maquina pasa» hasta que el humano juega; M2 punto gris en cada casilla donde puede jugar el humano (con y sin zoom); M4 doble recuadro en la casilla de la última jugada de la máquina. M3 ya estaba hecha.
- M10 (**probada en placa**): la calibración solo se omite con la tecla OK del teclado; antes bastaba cualquier botón o tecla y una de la placa 4 da pulsaciones falsas. Jugar solo con botones exige ahora el teclado.
- Bug de la lógica del juego encontrado con M2 (fix **probado en placa**: «va perfecto»): en la foto del tablero inicial salían 10 puntos y las jugadas válidas de las negras son solo 4 ((2,3), (3,2), (4,5), (5,4)). `patron_volteo_arm` daba «patrón encontrado» también cuando la ficha de al lado ya era del mismo color (0 fichas que voltear), así que valían las casillas pegadas a una ficha propia. Afectaba a la validación de la jugada del humano, a `humano_puede_mover` y a `elegir_mov` de la máquina. Arreglado en `reversi8_arm.asm`: solo es patrón si `longitud > 0`.
- M5-M8 (**probadas en placa por el usuario: «funciona perfecto»**; M7 comprobada además por JTAG, ver `[MED]`): M5 el 8led cuenta atrás 3, 2, 1 durante la confirmación y el led 2 se enciende mientras la máquina calcula; M6 el recuadro final añade jugadas de cada uno, tiempo medio de cálculo de la máquina y duración; M7 modo IDLE (`cpu_dormir`, bit 2 de `CLKCON`) cuando no hay nada que hacer, con un latido de 20 ms del timer5 para despertar (`#define DORMIR 0` lo apaga); M8 recuadro «Recalibrar» en el panel que repite la calibración en plena partida.
- Cambios de diseño de M5-M8: el panel sube el bloque «Turno» (y el aviso) para dejar sitio al recuadro; el recuadro final es más alto; el 8led ya no muestra la columna durante los 3 s. En M7, dormir va antes de medir el tiempo para que el profiling no cuente el sueño como cálculo.

**Ficheros tocados:** `reversi8_arm.asm` (`longitud > 0`), `pantalla.c` (`tratar_calibracion`, texto «Tecla OK»), `timer.c/.h` (latido del timer5, `cpu_dormir`), `entrada.c` (cuenta atrás), `pantalla.c/.h` (`pantalla_aviso_pasa`, `pantalla_marcar_maquina`, M2 en `pintar_tablero`), `reversi8_2026.c` (llama a las dos funciones nuevas), `tp.c/.h` (`tp_calibrar_error`, `TP_TOQUES`, promedio por cruz), `pantalla.c` (modo `MODO_COMPROBACION`, texto «Toque N de 2», mensaje con el error), `scripts/test_tp.c` (10 toques), `.cproject` (`scripts` excluido en Debug, Release y Placa), `PRACTICA3.md` (M8, M9), `MEMORIA_NOTAS.md`.

**Datos / medidas** `[MED]` `[CAL]` (placa 4, boli, 1 toque por cruz):
- Lecturas crudas de las 5 cruces (arriba izq., arriba der., abajo izq., abajo der., centro): (150, 672), (664, 669), (153, 206), (655, 192), (394, 431). Recorrido de unas 510 cuentas en X y 470 en Y.
- Error de cada cruz tocándola 3 veces tras calibrar (marca menos cruz, px): arriba izq. (−2, 0), arriba der. (+4, 0), abajo izq. (−1, −1), abajo der. (+5, +8), centro (−11, +5). Los 3 toques de una misma cruz caen a ±3 px entre sí.
- Con el dedo la calibración salía mucho peor que con la punta de un boli.
- Tamaño tras los cambios: 45.812 B de `.text`, 116 de `.data`, 824 de `.bss`.

**Decisiones de diseño** `[TSP]`/`[CAL]`:
- **Comprobación tras calibrar:** pantalla que enseña dónde cree el táctil que se toca, con las 5 cruces de referencia, para decidir en el momento si se repite. Si no se omitió la calibración, siempre se pasa por ella.
- **2 toques por cruz, promediados:** un solo toque a ojo caía a 8-11 px de donde luego se toca con cuidado, aunque los toques repetidos sean consistentes (±3 px); el fallo estaba en el punto de partida. Para el juego casi no importa (cuarto de 112 px y casilla ampliada de 56 px), así que no se hizo un método más complejo (afín o más puntos).

**Problemas y solución** `[PROB]`:
- Problema: al compilar la configuración Placa en Eclipse, el enlazado dio `multiple definition of Delay`, `cola_encolar`, `tp_init`, `tp_calibrar_pos`, `tp_calibrado`, `tp_calibrar_inicio` y `tp_calibrar_punto`, y además `undefined reference` a `_exit`, `_sbrk`, `_write`, `_kill`… → Causa: Eclipse compila todos los `.c` del proyecto, y `scripts/test_tp.c` (la prueba de la calibración para el PC, que incluye `tp.c` y define sus propias `Delay` y `cola_encolar`) entró en el enlazado del ARM; además usa `stdio` y arrastra la libc. Con `cs-make` no pasaba porque los makefiles de `Placa/` eran anteriores a ese fichero. → Solución: excluir `scripts` del build en las tres configuraciones (clic derecho en la carpeta → Resource Configurations → Exclude from Build, o `excluding="…|scripts|…"` en `.cproject`) y regenerar los makefiles.
- Problema: en esta placa la calibración fallaba o salía descentrada (a veces «No cuadra») → Causa: sobre todo calibrar con el dedo y con un único toque por cruz → Solución: usar la punta de un boli, 2 toques por cruz y la pantalla de comprobación para repetir.
- Problema: al depurar con gdb, la placa se quedó parada en `pc = 0x124` (excepción de instrucción indefinida) → Causa: se cerró gdb con un breakpoint de software puesto, y la instrucción de parada quedó en la RAM → Solución: no matar gdb con breakpoints puestos; para mirar el estado, `monitor resume` y `detach` sin breakpoints (o recargar con `reset init` + `load`).
- Observación sin resolver: la placa 4 emite un zumbido agudo continuo (pantalla o teclado). Con lo que sé parece hardware de la placa y no el programa, pero no se ha comprobado (por ejemplo, ver si suena igual con otra placa o con el reset desde la flash).

**Para la memoria:**
- `[PROB]` Un fichero de pruebas para el PC dentro del proyecto rompe el enlazado del ARM si el IDE lo compila con el resto; las pruebas del PC se dejan en `scripts/` y fuera del build.
- `[CAL]` Una pantalla de comprobación posterior a la calibración ayuda a ver su calidad; los datos de la placa 4 (ver `[MED]`) muestran que un toque por cruz queda a 8-11 px y que promediar 2 toques lo mejora.
- `[MED]` Un táctil resistivo repite a ±3 px, pero depende mucho de con qué se toca (el dedo calibra peor que la punta de un boli) y de la zona de la pantalla.

- `[MED]` M7 por JTAG (OpenOCD + gdb, sin tocar la placa): con breakpoints en `timer5_ISR` y `cpu_dormir` se alternan sin colgarse (la CPU duerme y el latido de 20 ms la despierta); `CLKCON` queda en `0x7ffc` (el bit 2 de IDLE no se borra solo y no molesta); `cola_perdidos` = 0. Al parar la CPU con gdb cae siempre en el vector de IRQ (`0x18`), lo esperado.
- `[PROB]` Con la CPU dormida gdb no puede escribir en memoria («Cannot access memory», no inserta breakpoints): para usar `scripts/jugar.py` hay que compilar con `#define DORMIR 0`. Con eso, la partida automática jugó bien 13 jugadas (legales, la máquina responde) y en la 14 (negras en fila 7, columna 1) se quedó sin llegar al siguiente turno, en dos intentos y con el mismo tablero; el programa acabó reiniciado o parado y el cable dio un error USB una vez. Sin resolver: puede ser un fallo del juego o del JTAG. No se llegó a ver el recuadro final de M6. Se dejó la placa con el programa bueno (`DORMIR` 1).

**Pendiente para la próxima sesión:**
- [ ] Ver el aviso de M1 en una partida en la que alguien pase turno (el resto de M1-M4, M10 y el arreglo de `patron_volteo_arm` ya están probados en placa).
- [ ] Jugar una partida entera hasta el recuadro final con M6 (la automática por gdb no llegó: ver `[PROB]` de hoy). Mirar si la jugada 14 de `scripts/jugar.py` cuelga el juego o es el cable JTAG.
- [ ] Restaurar `backup_flash.bin` en la placa anterior, que lleva nuestra versión en la flash (B8).
- [ ] Medir los rebotes del táctil (`TRP_MS`, `ENCUESTA_MS`, `TRD_MS`) si se quieren datos para la memoria.
- [ ] Memoria (Anexo I), ZIP y demo.
- [x] Pasos 7 y 10 en placa (hecho el 14/12).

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
