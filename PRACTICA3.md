
# PRACTICA 3 — Diseño de una plataforma independiente (Reversi 8 con LCD, tactil y flash)

> Resumen de trabajo sacado de `04_practica3/` (`PH_practica3_2026.pdf` = guion, `LCD - Touch Screen/P6_ARM.pdf`,
> ejemplo `LCD_2026`, ejemplos del fabricante en `S3CEV40/`) y del codigo de la P2. Lo que no viene en los
> documentos se marca como **[decision nuestra]** o **[verificar en placa]**.

**Entrega:** fecha pendiente (el guion dice que puede variar; mirar Moodle). Sera una **demostracion en placa**
tipo tutorial, con evaluacion tambien de los compañeros. Despues hay que restaurar `backup_flash.bin` en la placa.
ZIP unico por pareja: `p3_873042-Benedi_de_Arce_960280-Gimeno_Hernandez.zip` con la memoria en PDF + codigo fuente.

---

## 1. Que pide la practica

### A. Juego completo y pantalla LCD

| # | Que hay que hacer | ¿Necesita placa? |
|---|-------------------|------------------|
| A0 | Estudiar `P6_ARM.pdf` y la biblioteca `lcd.c` (frame buffer en RAM + copia al LCD por **DMA**). Son ficheros del fabricante: pueden tener bugs y malas practicas | No |
| A1 | Quitar la **espera activa** de `Lcd_Dma_Trans` (`while(ucZdma0Done)`): la RSI del DMA inserta un evento `evento_LCD_fin`. Mientras el DMA trabaja **no se pinta en el frame buffer ni se lanza otra transferencia**; si llega algo que pide repintar, se gestiona sin esperas activas y sin perder informacion | Si para probar |
| A2 | En `lcd.c` solo primitivas **genericas**; lo del juego en ficheros aparte | No |
| A3 | Pantalla inicial con instrucciones y "Pulsa pantalla/boton para jugar"; espera a que se toque | Si |
| A4 | Tablero a la izquierda, cuadrado lo mas grande posible, filas y columnas numeradas **0..7** | Si |
| A5 | Tactil: **calibracion** (adaptar coordenadas a la placa) y **zoom** por cuadrantes: tocar un cuadrante lo amplia; en zoom, tocar una casilla la elige y sale del zoom; tocar fuera vuelve a la vista normal. Casilla no valida (ocupada o que no voltea) → volver al tablero y pedir otra | Si |
| A6 | Ficha elegida parpadeando **3 veces/s durante 3 s** en su celda; tocar la pantalla en ese tiempo cancela | Si |
| A7 | A la derecha: **tiempo total de partida** (s) y **profiling**: ms acumulados en calculo del programa (sin el tiempo del usuario). `itoa` no esta en el proyecto: escribirla o buscarla | Si |
| A8 | Fin de partida: resultado y "Toca la pantalla para jugar de nuevo" → nueva partida | Si |
| A9 | Jugar **tanto con botones como con la tactil**. El tactil rebota como los botones: antirrebotes | Si |

Libertad para mejorar apariencia y funcionamiento.

### B. Plataforma independiente (flash)

| # | Que hay que hacer | ¿Necesita placa? |
|---|-------------------|------------------|
| B1 | Estudiar el ejemplo de Moodle (aqui: `S3CEV40/common/44binit_flash.s` + `ram_ice.ld`; `flash.ld` es para ejecutar desde la flash) | No |
| B2 | Identificar el codigo que **inicializa el controlador de memoria** (instrucciones + datos `SMRDATA`) | No |
| B3 | Identificar la **copia ROM → RAM** (usa etiquetas del linker script: `Image_RO_Limit`, `Image_RW_Base`, `Image_ZI_Base/Limit`) y entender que hace con ellas | No |
| B4 | Añadir esos codigos a **nuestro** `44binit.asm`, en `ResetHandler` tras desactivar las interrupciones (mismo sitio que en el ejemplo) | No |
| B5 | Quitar la parte de `44binit` que actualizaba el controlador de memoria (ya lo hace lo añadido) | No |
| B6 | Generar el binario y grabarlo: `arm-none-eabi-objcopy -O binary P3_873042_960280.elf P3_873042_960280.bin` y `openocd-0.7.0.exe -f test/arm-fdi-ucm.cfg -c "program P3_873042_960280.bin 0x00000000"` | Si |
| B7 | Comprobar que al resetear arranca en direcciones de flash y salta al `Main` en RAM | Si |
| B8 | Tras la demo: restaurar `backup_flash.bin` (Moodle) | Si |

### C. Mejoras opcionales (solo cuando este terminado lo obligatorio)

El guion da libertad para mejorar apariencia y funcionamiento. Elegidas **[decision nuestra]** (2026-11-30):

| # | Mejora | Notas |
|---|--------|-------|
| M1 | **Pasar turno y fin de partida real** | ✅ (2026-12-14, probado en placa; el aviso solo sale si alguien pasa turno): el humano pasa solo si no tiene jugada y la partida acaba cuando ninguno puede mover (2026-11-30); ahora el panel avisa «Pasas turno» o «Maquina pasa» (`pantalla_aviso_pasa`) hasta que el humano juega |
| M2 | **Marcar las jugadas validas** | ✅ (2026-12-14, probado en placa): punto gris en cada casilla legal, con y sin zoom; reutiliza `reversi8_jugada_valida` |
| M3 | **Marcador y turno** en el panel derecho | ✅ (2026-12-01): fichas negras/blancas y turno, junto al tiempo y el profiling. La maquina responde en el acto, asi que en pantalla el turno es siempre el del humano |
| M4 | **Resaltar la ultima jugada de la maquina** | ✅ (2026-12-14, probado en placa): doble recuadro en su casilla (`pantalla_marcar_maquina`) hasta que el humano juega |
| M5 | **8led y LEDs de apoyo** | ✅ (2026-12-14, probado en placa): 8led con la cuenta atras 3, 2, 1 durante los 3 s de confirmacion (en lugar de la columna); led 2 encendido mientras la maquina calcula (dura pocos ms, casi no se ve) |
| M6 | **Estadisticas al final de la partida** | ✅ (2026-12-14, probado en placa): el recuadro final lleva jugadas de cada uno, tiempo medio que tarda la maquina en elegir (en us, `pantalla_calculando` / `pantalla_marcar_maquina`) y duracion mm:ss |
| M7 | **Dormir la CPU mientras espera eventos** | Modo IDLE en vez de bucle de espera; despierta con cualquier interrupcion. El guion lo sugiere ("el procesador puede dormirse" mientras trabaja el DMA). Da para un apartado de la memoria. ✅ (2026-12-14, probado en placa; comprobado tambien por JTAG: el latido del timer5 despierta a la CPU): `cpu_dormir()` (`CLKCON` bit 2) cuando `atender` no ha tenido evento ni ha pintado; el timer5 da un latido de 20 ms para despertar (reloj y eventos que se cuelen) y el DMA, el tactil y los botones despiertan con su interrupcion. `#define DORMIR 0` en `pantalla.c` lo desactiva |
| M8 | **Recalibrar sin reiniciar** | Repetir la calibracion de 5 puntos sin resetear la placa. ✅ en parte (2026-12-14): desde la pantalla de comprobacion (M9) se puede repetir; ✅ (2026-12-14, probado en placa) en plena partida: recuadro «Recalibrar» abajo a la derecha del panel (solo si el tactil esta calibrado); calibra, comprueba y vuelve a la jugada con el tiempo corriendo |
| M10 | **Omitir la calibracion solo con la tecla OK** | ✅ (2026-12-14, probado en placa): antes la omitia cualquier boton o tecla y una pulsacion falsa (una tecla de la placa 4 da lecturas sueltas) la saltaba sin querer. Ahora solo `TECLA_OK` del teclado; los botones de la placa ya no la omiten |
| M9 | **Pantalla de comprobacion de la calibracion** | ✅ (2026-12-14, probado en placa): tras calibrar bien, las 5 cruces y una marca por cada toque; recuadros Repetir / Seguir. Si la calibracion no cuadra, dice a cuantos px quedo el centro (`tp_calibrar_error`). Medido en la placa 4 (15 toques sobre las cruces): los toques repetidos caen a ±3 px entre si, pero un solo toque de calibracion quedaba a 8-11 px; por eso (2026-12-14) cada cruz se toca `TP_TOQUES` = 2 veces y se promedian |

Descartadas: guardar calibracion o records en flash, sonido por IIS (coste); animacion de volteo en grises,
deshacer y modo 2 jugadores (2026-11-30).

Regla dura heredada: **las RSI deben ser ligeras, nunca espera activa dentro de una IRQ**.

---

## 2. Lo que vamos a necesitar

### 2.1 Hardware

| Dispositivo | Como se usa |
|-------------|-------------|
| LCD | 320x240, STN, 16 niveles de gris, 4 bits/pixel (`lcd.h`: `MLCD_320_240`, `BLACK = 0xf`, `WHITE = 0x0`). Se pinta en el frame buffer virtual (`LCD_VIRTUAL_BUFFER`) y `Lcd_Dma_Trans` lo copia al activo con **ZDMA0** (`pISR_ZDMA0 = Zdma0Done`) |
| Tactil (TSP) | En el ejemplo del fabricante (`S3CEV40/TouchScreen_Test/tp.c`): interrupcion **EINT2**, lectura de X/Y con el **ADC** (`rADCCON`, `rADCDAT`, `rPDATE`). El ejemplo hace espera activa sobre el ADC dentro de la RSI: **no vale tal cual** |
| Botones, 8led, LEDs, timers | Como en la P2 (`button.c`, `entrada.c`, `timer.c`, `timer2.c`). El timer2 sirve para el profiling y el tiempo de partida **[decision nuestra]** |
| Flash | Arranque en `0x00000000`; el programa se enlaza para RAM (`0x0C000000`) y se copia al arrancar |

### 2.2 Memoria

- Frame buffers del LCD (`lcd.h`): activo en `0x0C300000` y virtual justo detras, 38.400 B cada uno
  (`LCD_BUF_SIZE` = 320 × 240 / 2) → hasta `0x0C325800`. No chocan con la pila de depuracion de la P2
  (`0x0C7FE000`, 1200 B). Comprobado en el `.map` (2026-11-30): el programa acaba en `0x0C007598` (~30 KB),
  muy lejos de `0x0C300000`.
- Con flash, el linker script tiene que dar las etiquetas `Image_*` que usa la copia ROM → RAM. El nuestro ya
  las define (se ven en el `.map`: `Image_RO_Limit`, `Image_RW_Base`, `Image_ZI_Base/Limit`) y equivale al
  `ram_ice.ld` del ejemplo (`ProgramFlash.txt`, caso «copiar de flash a RAM»): **no hay que cambiarlo**.

### 2.4 Bugs y malas practicas del material del fabricante (revision del paso 3)

`lcd.c`:
- `Lcd_Dma_Trans` espera activa `while(ucZdma0Done)` → **quitada** (A1): ahora vuelve al lanzar el DMA y
  `Zdma0Done` encola `EV_LCD_FIN` (ver §4).
- `rNCACHBE1` tenia inicio y fin al reves para la disposicion de `lcd.h` (activo **antes** que el virtual):
  zona no cacheable vacia. **Corregido** (activo → fin del virtual, redondeado a 4 KB). Poco efecto real porque
  la cache del S3C44B0X es write-through, pero era incorrecto.
- `LCD_PutPixel` no recorta: un pixel fuera de 0..319 / 0..239 escribe fuera del buffer (negativos: en el
  buffer activo). Tampoco enmascara el color a 4 bits (`TRANSPARENCY = 0xff` romperia los pixeles vecinos).
- `Lcd_DisplayString` esta vacia; `Lcd_DisplayChar`, `Lcd_DisplayShort`, `Lcd_Anti_Disp`, `Lcd_DspHz16` y
  `LcdVirtualToTrue` estan declaradas pero no existen (error de enlace si se usan).
- `Lcd_DspAscII8x16`: `strlen` en cada vuelta del bucle; un caracter >= 161 (ñ, tildes en Latin-1) corta el
  resto de la cadena → textos del LCD solo en ASCII.
- `Lcd_Init` hace `rPDATE &= 0x0e`: el puerto E lo comparte con el tactil (`tp.c` escribe `rPDATE = 0xb8`)
  → inicializar el tactil **despues** del LCD. Tambien desenmascara `BIT_GLOBAL` por su cuenta.
- `Lcd_Clr`/`Lcd_Active_Clr` escriben `WHITE` por palabra: solo funciona porque `WHITE = 0`.
- Comentario de `DW` dice "media palabra" y vale `DMA_Byte`. Avisos de parentesis de la macro `LCD_PutPixel`
  (la precedencia es correcta) y faltaban `<string.h>`/`<stdlib.h>` (añadidos).

`tp.c` (`S3CEV40/TouchScreen_Test`), no se copia tal cual:
- RSI de EINT2 con `DelayTime(1000)` ×2, `DelayTime(3000)`, esperas activas al ADC (10 conversiones) y
  `Uart_Printf`: todo lo que no se puede hacer en una IRQ.
- `TS_init` machaca `rINTMOD`, `rINTCON`, `rCLKCON` y deja `rINTMSK = ~(GLOBAL|EINT2)`: **enmascara todo lo
  demas** (botones, timers, DMA).
- Bug en Y: `240*(Pt[5] - Xmin)/(Ymax - Ymin)` usa `Xmin` en vez de `Ymin`.
- Calibracion de 2 esquinas por UART con `while(CheckTSP)` en el programa principal. La nuestra: 5 puntos (§4).
- Borra el pendiente al final de la RSI tras los retardos: no hay antirrebotes real.
- Lo aprovechable: los valores de `rPDATE` para medir X (`0x68`, AIN1) y Y (`0x98`, AIN0), el de reposo
  (`0xb8`), `rEXTINT` de EINT2 y `rADCPSR`.

### 2.3 Ficheros

| Fichero | Contenido |
|---------|-----------|
| `lcd.c/.h` | Del profesorado. Sin espera activa del DMA (A1); añadida la primitiva generica `Lcd_Draw_Circle`; quitado `Lcd_Test` |
| `Bmp.c/.h`, `common/AscII*.c` | Del profesorado (bitmaps y fuentes). `Bmp.c` ya no lo usa nadie (solo lo usaba `Lcd_Test`) |
| `cola.c/.h` ✅ | Cola de eventos RSI → programa principal |
| `pantalla.c/.h` ✅ | Lo especifico del juego: bucle de eventos, pantalla inicial, tablero, parpadeo, tiempos, fin, calibracion y zoom |
| `tp.c/.h` ✅ | Tactil: init, RSI EINT2, lectura ADC sin esperas activas (timer4), antirrebotes, calibracion de 5 puntos. Prueba en el PC: `scripts/test_tp.c` |
| `eventos.h` | Nuevos ids: `EV_LCD_FIN`, `EV_PULSACION`, `EV_SUELTA`, `EV_TECLA`, `EV_JUGADA_INVALIDA`; falta el toque |
| `common/44binit.asm` | Apartado B (el linker script no cambia) |

---

## 3. Lo que sobra o hay que cambiar del codigo de la P2

- `teclado.c/.h` y la RSI de EINT1 de `button.c` / `entrada_tecla` de `entrada.c`: opcional de la P2,
  la P3 no lo pide. **Se deja tal cual** hasta preguntarle al profesor **[decision nuestra, 2026-11-30]**.
- `entrada.c`: la entrada F/C con el 8led pasa a ser una de las dos formas de jugar; la confirmacion con
  parpadeo pasa a la ficha en el LCD (A6). El 8led **se mantiene** y ademas muestra la cuenta atras de los
  3 s de confirmacion (M5) **[decision nuestra, 2026-11-30]**.
- Indices: la P2 muestra 1-8 en el 8led; la P3 numera **0..7** en el LCD. El 8led pasa tambien a **0..7**
  **[decision nuestra, 2026-11-30]**. ✅ Hecho en `entrada.c` (2026-11-30): `n` va de 0 a 7 y `SIN_VALOR` (-1)
  marca que aun no se ha elegido; el teclado sigue con teclas 1-8 y se traduce a 0-7 (`n = tecla - 1`).
- `reversi8()`: ✅ la jugada del humano se valida (`reversi8_jugada_valida`, la llama `entrada.c` al elegir la
  columna) y si el humano no tiene ninguna jugada **pasa turno solo**; si luego la maquina tampoco puede, fin
  (2026-11-30). Hacia falta: con la validacion y sin paso, la partida se quedaria colgada.
- `Main`: ✅ inicio → (partida → fin) sin fin: se vuelve a jugar (A8) (2026-11-30).
- `lcd.c`: ✅ `Lcd_Test` quitado (2026-11-30).
- `.project`/`.cproject` ya renombrados a `P3_873042_960280`.

---

## 4. Diseño

### 4.1 Arquitectura (paso 5, 2026-11-30)

**Las RSI solo encolan eventos; todo lo demas corre en el programa principal.**

```
RSI timer0 (antirrebotes) -- EV_PULSACION / EV_SUELTA / EV_TECLA --+
RSI timer1 (entrada) ------- EV_TIMER1 -----------------------------+
RSI ZDMA0 (LCD) ------------ EV_LCD_FIN ----------------------------+--> cola.c --> pantalla.c: atender()
(pendiente) tactil --------- EV_TOQUE ------------------------------+        |-- entrada.c (botones)
                                                                             +-- pintar + Lcd_Dma_Trans
```

- `cola.c`: cola circular de 32 eventos (id + dato de 32 bits). Un productor (las RSI, que no se anidan) y un
  consumidor (Main): `escribir` solo lo cambian las RSI y `leer` solo Main → sin exclusion mutua. Cada
  evento encolado queda tambien en la pila de depuracion. Si se llena, se descarta y se cuenta en `cola_perdidos`.
- `entrada.c` (maquina F/C/confirmar de la P2) ya no la llaman las RSI sino `pantalla.c` al sacar los eventos:
  un solo contexto, sin carreras. Como ahora `guardar_eventos` se llama tambien desde Main, deshabilita las
  IRQ (bit I del CPSR; Main corre en modo SVC) mientras escribe.
- `reversi8()` no cambia de forma: donde esperaba la jugada llama a `pantalla_esperar_jugada`, que da vueltas a
  `atender()` hasta que `entrada` tiene una jugada confirmada.
- `Main`: `pantalla_inicio(); while (1) { reversi8(); pantalla_fin(); }`.

**`atender()`** (una vuelta del bucle de espera): saca como mucho un evento y lo reparte; si la partida lleva
un segundo mas, marca la pantalla sucia; si esta sucia **y no hay DMA en curso**, redibuja la pantalla entera
en el buffer virtual y lanza el DMA.

**A1 (DMA sin espera activa):** `dma_en_curso` se pone a 1 al lanzar y a 0 al sacar `EV_LCD_FIN`. Con un DMA
en curso no se pinta ni se lanza otro; lo que pida repintar solo deja `sucia = 1` y se pinta, con el estado
de ese momento, en la primera vuelta tras `EV_LCD_FIN`. No se pierde nada porque se pinta desde el estado,
no desde una lista de cambios.

**Profiling (A7):** cada vuelta de `atender` mide desde el final de la anterior y solo suma al **calculo** si ha
trabajado (atender un evento o repintar por un cambio). El repintado que solo avanza el reloj **no cuenta**: si
no, el calculo creceria cada segundo mientras el usuario piensa. Lo que hace `reversi8` entre dos esperas
(jugada del humano, IA, volteos) lo suma la primera vuelta al volver (`trabajo_pendiente`) o, tras la ultima
jugada, `pantalla_fin`. El tiempo de partida se muestra en mm:ss.

**Modos de `pantalla.c`:**

| Modo | Pantalla | Eventos |
|------|----------|---------|
| `MODO_INICIO` | Instrucciones + "Pulsa pantalla o boton" | Pulsacion o tecla → partida nueva |
| `MODO_PARTIDA` | Tablero + panel (tiempo, calculo) + seleccion de `entrada_seleccion` | A `entrada.c` |
| `MODO_FIN` | Tablero final + recuadro con resultado | Pulsacion o tecla → partida nueva |

Seleccion con botones (A9): fila elegida en gris claro, casilla en gris oscuro; al confirmar, la ficha
parpadea en su celda (recuadrada) con el temporizador de la P2 (3 conmutaciones/s, 3 s). Casilla no valida →
`EV_JUGADA_INVALIDA` y se vuelve a pedir la fila.

Disposicion: celdas de 28 px, tablero en x, y = 12..236 con los numeros 0-7 arriba y a la izquierda; panel
derecho desde x = 244 (tiempo, calculo, marcador y turno).

**Tactil (paso 8, 2026-12-02):** `tp.c` encola `EV_TOQUE` (dato = `TP_DATO(x, y)`, pixeles si esta calibrado).
Un toque lanza una maquina con timer4 (rebote → X → Y → comprobar que sigue → espera a que suelte → rebote)
sin esperas activas. `pantalla.c` calibra al arrancar (`MODO_CALIBRACION`, 5 cruces) y luego va a la pantalla
inicial; tras cada cambio de pantalla o cruz ignora 0,5 s (`GUARDA_US`).
**Zoom y toques en partida (paso 9, 2026-12-02):** `pantalla.c` dibuja el tablero entero (celdas de 28 px) o un
cuadrante de 4x4 (56 px) en el mismo hueco. Tocar un cuarto lo amplia; en el zoom, tocar una casilla llama a
`entrada_proponer` (valida: parpadea 3 s; no valida: vuelve a pedir) y sale del zoom; tocar fuera o pulsar un
boton tambien. Parpadeando, un toque llama a `entrada_cancelar`. Cada toque aceptado reinicia la guarda de 0,5 s.
Para que el tactil reutilice la confirmacion hara falta en `entrada.c` algo como `entrada_proponer(f, c)`
(saltar a CONFIRMAR con una casilla) y `entrada_cancelar()`.

### 4.2 Decisiones

Decidido **[decision nuestra, 2026-11-30]**:

- **Botones + LCD**: el 8led funciona como en la P2 y ademas el LCD resalta la fila elegida y luego la casilla;
  al confirmar, parpadeo de A6.
- **Calibracion**: **5 puntos** (4 esquinas + centro), siempre al arrancar y solo ahi; ajuste lineal por eje con
  promedios. El centro debe caer a 12 px de su cruz o se repite. Un boton la omite: se juega solo con botones y
  el tactil queda desactivado (2026-12-02).
- **Lectura del tactil**: la RSI de EINT2 solo encola el toque; el antirrebotes con timer (como los botones)
  lanza las conversiones del ADC y las lee en pasos cortos, sin esperas activas.
- **Profiling (A7)**: cuenta todo lo que no es esperar un evento (IA, volteos, validar jugada y pintar el
  frame buffer), salvo el repintado que solo avanza el reloj (2026-12-01).
- **Repintado**: cada cambio redibuja la **pantalla entera** en el frame buffer desde el estado del juego y
  lanza un DMA. Sin repintados parciales.
- **Zoom (A5)**: **4 cuadrantes de 4x4**; tocar un cuarto lo amplia.
- **Turno y color**: como en la P2 (humano negras, empieza el humano). `reversi8` solo cambia la espera de la
  jugada, la validacion y el paso automatico.
- **Fin de partida (A8)**: recuadro encima del tablero final con ganador, fichas, estadisticas (M6) y
  "Toca la pantalla para jugar de nuevo".
- **Pila de depuracion** (`lista.c`): se mantiene.

---

## 5. Paso a paso

Estado: ✅ hecho · ⬜ pendiente. Detalle de cada sesion en [MEMORIA_NOTAS.md](MEMORIA_NOTAS.md).

**Fuera del laboratorio**

1. ✅ Crear el proyecto P3 desde la P2 + biblioteca del LCD. *(2026-11-30)*
2. ✅ Importar en Eclipse, añadir `common` a los includes y compilar (`lcd.c` y `Bmp.c` sin integrar). *(2026-11-30)*
3. ✅ Revisar `lcd.c` y `tp.c` del fabricante: bugs y malas practicas en §2.4. *(2026-11-30)* `P6_ARM.pdf` leido (2026-12-01).
4. ✅ Limpieza de la P2 (§3): 8led a 0..7. *(2026-11-30)* Lo demas de §3 (validar jugada, volver a jugar,
   quitar `Lcd_Test`) va con A5, A8 y la integracion del LCD.
5. ✅ Quitar la espera activa del DMA (A1) y diseñar la interfaz (§4): cola de eventos, `pantalla.c` con
   pantalla inicial, tablero, parpadeo, tiempo, profiling y fin. *(2026-11-30)* Compila y enlaza; **sin probar
   en placa**: el paso 7 es comprobarlo.
6. ✅ Estudiar el arranque desde flash (B1-B5): en `common/44binit.asm`, y si ya se ejecuta en RAM se salta todo. *(2026-12-01)*

**En el laboratorio**

7. ✅ LCD: probar en placa la pantalla inicial, el tablero, el parpadeo y el fin jugando con botones
   (A3, A4, A6, A7, A8). Ajustar posiciones y tamaños si hace falta. *(2026-12-14)* Probado en la placa 4.
8. ✅ Tactil: lectura, antirrebotes y calibracion (A5). *(2026-12-02)* Probado en placa; tiempos de rebote
   (`TRP_MS`, `ENCUESTA_MS`, `TRD_MS` de `tp.c`) aun por medir.
9. ✅ Zoom, validacion de jugada, parpadeo y cancelacion (A5, A6). *(2026-12-02)* Probado en placa.
10. ✅ Tiempo de partida, profiling y fin de partida (A7, A8). *(2026-12-14)* Panel y tiempos repasados en la placa 4.
11. ✅ Jugar con botones y tactil (A9). *(2026-12-02)* Probado en placa, incluido tocar para jugar de nuevo.
12. ✅ Grabar en flash y arrancar sin PC (B6, B7). *(B6 y arranque sin PC 2026-12-01; B7 con gdb 2026-12-02)* Falta B8 (restaurar el backup tras la demo, paso 14).

**Opcional (cuando este lo obligatorio)**

13. ⬜ Mejoras de §1.C (M1-M7).

**Cierre**

14. ⬜ Memoria (§6), ZIP y demo. Restaurar `backup_flash.bin` (B8).

---

## 6. Memoria (Anexo I del guion)

Maximo ~10 hojas o 4.000 palabras (sin indices ni apendices). Obligatorio:

1. **Resumen ejecutivo** (una cara como maximo, se lee como documento independiente).
2. **Estructura del proyecto.**
3. **Como se consigue que el codigo se cargue en RAM** (apartado B).
4. **Metodo de calibracion de la pantalla tactil.**
5. **Codigo fuente comentado**, solo el nuevo de la P3, con cabecera en cada funcion.
6. **Problemas encontrados y soluciones.**
7. **Conclusiones**, valorando el proyecto final.

Claro y conciso. Seguir `01_documentacion/Notas_memoria_tecnica_2026_v1.pdf`. Las herramientas de la memoria
de la P2 (`memoria/md2eupt.py`, `portada.py`, `generar.ps1`, `recursos/`) se pueden traer cuando toque.

---

## 7. Material de apoyo y para que sirve

| Documento | Para que |
|-----------|----------|
| `04_practica3/PH_practica3_2026.pdf` | **Guion**: la fuente de verdad |
| `04_practica3/LCD - Touch Screen/P6_ARM.pdf` | Funcionamiento del LCD y su controlador |
| `04_practica3/LCD - Touch Screen/LCD_2026/` | Ejemplo del LCD (origen de `lcd.c`, `Bmp.c`, fuentes) |
| `04_practica3/S3CEV40/TouchScreen_Test/` | Ejemplo del tactil del fabricante (`tp.c`, EINT2 + ADC) |
| `04_practica3/S3CEV40/common/44binit_flash.s`, `ram_ice.ld`, `ProgramFlash.txt` | Ejemplo de arranque desde flash (SMRDATA, copia ROM → RAM) |
| `04_practica3/S3CEV40/Flash_Test/`, `LCD_Test/`, `DMA_Test/` | Otros ejemplos del fabricante (consulta) |
| `00_entorno/GuiaEntorno.pdf` | Eclipse + openOCD |
| `01_documentacion/manuales/placa_S3C44B0X/` | Manual del S3C44B0X (LCD, ZDMA, ADC, memoria) |
| `PRACTICAS/P2_873042_960280/` | Codigo, memoria y notas de la P2 |
