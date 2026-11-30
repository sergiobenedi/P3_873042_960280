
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
| B1 | Estudiar el ejemplo de Moodle (aqui: `S3CEV40/common/44binit_flash.s` + `flash.ld`) | No |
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
| M1 | **Pasar turno y fin de partida real** | Boton "Pasar" en el tactil, activo solo si no hay jugada legal; la partida acaba cuando ninguno puede mover (hoy solo acaba con el tablero lleno y no se puede pasar) |
| M2 | **Marcar las jugadas validas** | Punto gris en cada casilla legal; reutiliza la comprobacion de jugada valida que ya pide A5 |
| M3 | **Marcador y turno** en el panel derecho | Fichas negras/blancas en directo y a quien le toca, junto al tiempo y el profiling |
| M4 | **Resaltar la ultima jugada de la maquina** | Recuadro o ficha invertida para ver que ha hecho |
| M5 | **8led y LEDs de apoyo** | 8led: cuenta atras de los 3 s de confirmacion; un LED encendido mientras la maquina calcula |
| M6 | **Estadisticas al final de la partida** | N.º de jugadas, tiempo medio de calculo de la maquina y duracion de la partida |
| M7 | **Dormir la CPU mientras espera eventos** | Modo IDLE en vez de bucle de espera; despierta con cualquier interrupcion. El guion lo sugiere ("el procesador puede dormirse" mientras trabaja el DMA). Da para un apartado de la memoria |
| M8 | **Recalibrar sin reiniciar** | Repetir la calibracion de 5 puntos sin resetear la placa |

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
  (`0x0C7FE000`, 1200 B). Comprobar en el `.map` que el programa (`.text`/`.data`/`.bss` desde `0x0C000000`)
  no llega a `0x0C300000` **[verificar en el .map]**.
- Con flash, el linker script tiene que dar las etiquetas `Image_*` que usa la copia ROM → RAM.

### 2.3 Ficheros (previsto)

| Fichero | Contenido |
|---------|-----------|
| `lcd.c/.h` | Del profesorado. Quitar la espera activa del DMA, añadir solo primitivas genericas |
| `Bmp.c/.h`, `common/AscII*.c` | Del profesorado (bitmaps y fuentes) |
| `tp.c/.h` (nuevo) | Tactil: init, RSI EINT2, lectura ADC sin esperas activas en la IRQ, antirrebotes, calibracion |
| `pantalla.c/.h` (nuevo) | Lo especifico del juego: pantalla inicial, tablero, zoom, parpadeo, tiempos, fin de partida |
| `eventos.h` | Nuevos ids: `evento_LCD_fin`, toques del tactil… |
| `common/44binit.asm`, linker script | Apartado B |

---

## 3. Lo que sobra o hay que cambiar del codigo de la P2

- `teclado.c/.h` y la rama `BOTON_TECLADO` de `button.c` / `entrada_tecla` de `entrada.c`: opcional de la P2,
  la P3 no lo pide. **Se deja tal cual** hasta preguntarle al profesor **[decision nuestra, 2026-11-30]**.
- `entrada.c`: la entrada F/C con el 8led pasa a ser una de las dos formas de jugar; la confirmacion con
  parpadeo pasa a la ficha en el LCD (A6). El 8led **se mantiene** y ademas muestra la cuenta atras de los
  3 s de confirmacion (M5) **[decision nuestra, 2026-11-30]**.
- Indices: la P2 muestra 1-8 en el 8led; la P3 numera **0..7** en el LCD. El 8led pasa tambien a **0..7**
  **[decision nuestra, 2026-11-30]**.
- `reversi8()`: falta comprobar que la jugada del usuario es legal (lo pide A5) y el "paso" de turno.
- `Main`: al acabar la partida no se vuelve a empezar; la P3 pide jugar de nuevo (A8).
- `lcd.c`: `Lcd_Test` (demo del fabricante) sobra cuando este integrado.
- `.project`/`.cproject` ya renombrados a `P3_873042_960280`.

---

## 4. Diseño

Pendiente: maquina de estados de la interfaz (inicio → partida → zoom → parpadeo → fin), gestion de
`evento_LCD_fin` (marca "pantalla sucia" y repintar al acabar el DMA).

Decidido **[decision nuestra, 2026-11-30]**:

- **Botones + LCD**: el 8led funciona como en la P2 y ademas el LCD resalta la fila elegida y luego la casilla;
  al confirmar, parpadeo de A6.
- **Calibracion**: **5 puntos** (4 esquinas + centro) al arrancar; ajuste lineal por eje con promedios.
- **Lectura del tactil**: la RSI de EINT2 solo encola el toque; el antirrebotes con timer (como los botones)
  lanza las conversiones del ADC y las lee en pasos cortos, sin esperas activas.
- **Profiling (A7)**: cuenta todo lo que no es esperar un evento (IA, volteos, validar jugada y pintar el
  frame buffer).
- **Repintado**: cada cambio redibuja la **pantalla entera** en el frame buffer desde el estado del juego y
  lanza un DMA. Sin repintados parciales.
- **Zoom (A5)**: **4 cuadrantes de 4x4**; tocar un cuarto lo amplia.
- **Turno y color**: como en la P2, sin tocar `reversi8`.
- **Fin de partida (A8)**: recuadro encima del tablero final con ganador, fichas, estadisticas (M6) y
  "Toca la pantalla para jugar de nuevo".
- **Pila de depuracion** (`lista.c`): se mantiene.

---

## 5. Paso a paso

Estado: ✅ hecho · ⬜ pendiente. Detalle de cada sesion en [MEMORIA_NOTAS.md](MEMORIA_NOTAS.md).

**Fuera del laboratorio**

1. ✅ Crear el proyecto P3 desde la P2 + biblioteca del LCD. *(2026-11-30)*
2. ⬜ Importar en Eclipse, añadir `common` a los includes y compilar (`lcd.c` y `Bmp.c` sin integrar).
3. ⬜ Leer `P6_ARM.pdf`, `lcd.c` y `tp.c` del fabricante; apuntar bugs y malas practicas.
4. ⬜ Limpieza de la P2 (§3).
5. ⬜ Quitar la espera activa del DMA (A1) y diseñar la interfaz (§4).
6. ⬜ Estudiar el arranque desde flash (B1-B5).

**En el laboratorio**

7. ⬜ LCD: pantalla inicial y tablero (A3, A4).
8. ⬜ Tactil: lectura, antirrebotes y calibracion (A5).
9. ⬜ Zoom, validacion de jugada, parpadeo y cancelacion (A5, A6).
10. ⬜ Tiempo de partida, profiling y fin de partida (A7, A8).
11. ⬜ Jugar con botones y tactil (A9).
12. ⬜ Grabar en flash y arrancar sin PC (B6, B7).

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
| `04_practica3/S3CEV40/common/44binit_flash.s`, `flash.ld`, `ProgramFlash.txt` | Ejemplo de arranque desde flash (SMRDATA, copia ROM → RAM) |
| `04_practica3/S3CEV40/Flash_Test/`, `LCD_Test/`, `DMA_Test/` | Otros ejemplos del fabricante (consulta) |
| `00_entorno/GuiaEntorno.pdf` | Eclipse + openOCD |
| `01_documentacion/manuales/placa_S3C44B0X/` | Manual del S3C44B0X (LCD, ZDMA, ADC, memoria) |
| `PRACTICAS/P2_873042_960280/` | Codigo, memoria y notas de la P2 |
