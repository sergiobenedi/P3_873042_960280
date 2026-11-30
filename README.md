
# P3_873042_960280 — Proyecto Hardware, Practica 3 (UNIZAR)

Autores: Sergio Benedi (NIP 873042), Pablo Gimeno (NIP 960280).

> ⚠️ Este CLAUDE.md y [README.md](README.md) son gemelos: cualquier cambio relevante en uno debe reflejarse en el otro.

## Que es esto

Practica 3 de la asignatura Proyecto Hardware (3º Ingenieria Informatica, UNIZAR):
**diseño de una plataforma independiente**. Juego **Reversi de 8 casillas** sobre una placa ARM7
con SoC **Samsung S3C44B0X**, ahora con **pantalla LCD** (frame buffer + DMA), **pantalla tactil**
(calibracion y zoom) y el programa **grabado en la flash** para jugar sin PC.
Parte del codigo de la Practica 2 (botones con antirrebotes, 8led, timers, pila de depuracion, entrada de jugada).
Toolchain: Eclipse + ARM Sourcery GCC + openOCD (JTAG).

## Instrucciones para Eclipse

1. Colocar los fuentes en vuestro workspace (proyecto `P3_873042_960280`, ya renombrado en `.project`/`.cproject`).

2. En la configuracion del proyecto hay que incluir el directorio common para que encuentre los archivos.
   Esto se hace en la configuracion del proyecto. Lo hareis en tres sitios:
	- ARM Sourcery Windows GCC Assembler >> Directories
	- ARM Sourcery Windows GCC C compiler >> Directories
   En cada sitio se selecciona add y se añade la carpeta common

3. Seguir las indicaciones de GuiaEntorno.pdf para crear el proyecto,
   utilizar una herramienta externa (openOCD) y
   configurar la depuracion (ver apartado 1.1.2. Depuracion sobre la placa ARM)

4. En el apartado 1.1.2.3 piden introducir la ubicacion del ejecutable openocd.
   Este ejecutable se encuentra en:
        C:\Program Files\EclipseARM\openocd-0.7.0\bin\openocd-0.7.0.exe
 
5. Habra que añadir el path tanto en el proyecto
   como en la configuracion del Jtag (openOCD).
   En el segundo caso hay que ponerlo en environment.

6. Al configurar el modo de depuracion en el punto 4 del guion haremos dos cambios. 
	- Para evitar problemas con el path en lugar de poner arm-none-eabi-gdb pondremos la direccion absoluta: 
		C:\Program Files\EclipseARM\sourcery-g++-lite-arm-2011.03\bin\arm-none-eabi-gdb.exe
	- En la pestaña startup no activaremos la opcion 'Set Breakpoint at' ni 'resume'.
	  No pasa nada por hacerlo, sencillamente como en el codigo no hay ningun start, se ignora

7. Las configuraciones de depuracion (`*.launch`) no van al repo: crearlas de nuevo en Eclipse para la P3.

## Estructura

Heredado de la P2 (sin cambios por ahora):

- [main.c](main.c) — punto de entrada (`Main`): `sys_init()`, `inicializar_perifericos()` y `reversi8()`.
- [reversi8_2026.c](reversi8_2026.c) / [.h](reversi8_2026.h) — logica del juego. La partida acaba cuando `vacias` llega a 0.
- [reversi8_arm.asm](reversi8_arm.asm) — `patron_volteo_arm` (ARM), llama a `color_ficha_thumb`.
- [reversi8_thumb.asm](reversi8_thumb.asm) — `color_ficha_thumb` (Thumb).
- [led.c](led.c) / [.h](led.h) — los 2 LEDs de la placa.
- [8led.c](8led.c) / [.h](8led.h) — display de 8 segmentos.
- [button.c](button.c) / [.h](button.h) — pulsadores por EINT6-7 y maquina antirrebotes con timer0 (tambien atiende el teclado por EINT1).
- [teclado.c](teclado.c) / [.h](teclado.h) — teclado matricial (opcional de la P2; la P3 no lo pide, ver PRACTICA3.md §3).
- [timer.c](timer.c) / [.h](timer.h) — timer0 de un disparo (antirrebotes) y temporizador de la entrada (timer1/timer2).
- [entrada.c](entrada.c) / [.h](entrada.h) — maquina de estados de la entrada de jugada con botones y 8led.
- [timer2.c](timer2.c) / [.h](timer2.h) — medicion de tiempos con timer2 (1/32 µs).
- [eventos.h](eventos.h), [lista.c](lista.c) / [.h](lista.h) — pila de depuracion circular de 150 eventos en `0x0C7FE000`.

Nuevo de la P3 (copiado tal cual del material del profesorado, `LCD_2026`, aun sin integrar):

- [lcd.c](lcd.c) / [.h](lcd.h) — biblioteca del LCD 320x240, 16 grises: primitivas de dibujo sobre el frame buffer y `Lcd_Dma_Trans` (ZDMA0) **con espera activa** que hay que quitar. Incluye `Lcd_Test` de ejemplo.
- [Bmp.c](Bmp.c) / [.h](Bmp.h) — bitmaps (puntero del raton) usados por `lcd.c`. Ojo: `Bmp.c` hace `#include "bmp.h"` en minusculas.
- [common/AscII6x8.c](common/AscII6x8.c), [common/AscII8x16.c](common/AscII8x16.c) — fuentes de caracteres para el LCD.

Soporte de placa:

- [common/](common/) — soporte de placa suministrado (`44b.h`, `44blib.*`, `44binit.asm`,
  script de arranque, linker script). **No modificar salvo indicacion explicita.** Excepcion de la P3:
  el apartado B pide cambiar `44binit.asm` (y el linker script) para arrancar desde la flash.
- [emulador/](emulador/) — arranque para el modo emulador (`init_b_2026.asm`, linker script propio).
- `Debug/`, `Placa/` — salida de compilacion de Eclipse. Generado, no va al repo.

## Convenciones del codigo base

- Cabecera de fichero estandar (Fichero/Autor/Descrip/Version) en cada .c/.h — mantenerla al crear ficheros nuevos.
- Comentarios y nombres en español, sin tildes en el codigo (ASCII), coherente con el resto del proyecto.
- Las RSI son ligeras: nunca espera activa dentro de una IRQ, y no comparten variables con el programa principal (se expone con funciones).
- `lcd.c` solo admite primitivas **genericas**; lo especifico del juego va en ficheros aparte (lo pide el guion).
- No tocar `common/` ni los scripts de arranque/linker salvo lo que pida el guion (apartado B).

## Estado

- Inicio de la P3: codigo de la P2 + biblioteca del LCD copiada, sin integrar todavia.
- Plan, lo que sobra de la P2 y paso a paso: [PRACTICA3.md](PRACTICA3.md).
- Cuaderno de sesiones: [MEMORIA_NOTAS.md](MEMORIA_NOTAS.md). Cuando se pida "apuntalo", añadir
  una entrada con la plantilla de su §3 y una fila en el registro de horas.

## Documentacion de la practica

Fuera del repo, en `../../04_practica3/` (acceso directo `P3_DOCUMENTACION`): guion `PH_practica3_2026.pdf`,
`LCD - Touch Screen/` (guion del LCD `P6_ARM.pdf` y ejemplo `LCD_2026`) y `S3CEV40/` (ejemplos del fabricante:
`TouchScreen_Test`, `Flash_Test`, `common/44binit_flash.s`, `common/flash.ld`).
Resumida en [PRACTICA3.md](PRACTICA3.md) para no releer los PDFs.
