/*********************************************************************************************
* Fichero:		lista.c
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		pila de depuracion: lista circular de los ultimos 150 eventos
* Version:	3.0
*********************************************************************************************/

/*--- ficheros de cabecera ---*/
#include "lista.h"

/*--- variables globales del modulo ---*/
/* La pila vive en una direccion fija (no en .bss) para encontrarla siempre en la vista Memory */
static volatile evento_t * const pila = (volatile evento_t *) PILA_DEP_BASE;

/* Siguiente hueco a escribir (el ultimo evento esta en indice - 1). P3: la llaman las RSI y tambien
 * el programa principal (entrada.c), asi que guardar_eventos enmascara las IRQ mientras escribe */
static volatile unsigned int indice = 0;

/*--- codigo de las funciones ---*/
void lista_inicializar(void)
{
	unsigned int i;

	for (i = 0; i < NUM_EVENTOS; i++)
	{
		pila[i].id = 0;
		pila[i].instante = 0;
	}
	indice = 0;
}

/* Pone el bit I del CPSR (IRQ deshabilitadas) y devuelve el CPSR anterior. Main corre en modo SVC
 * (44binit.asm), asi que puede cambiarlo. En una RSI el bit I ya esta puesto: no cambia nada */
static unsigned int irq_deshabilitar(void)
{
	unsigned int cpsr, tmp;

	asm volatile ("mrs %0, cpsr\n\torr %1, %0, #0x80\n\tmsr cpsr_c, %1"
	              : "=r" (cpsr), "=r" (tmp) : : "memory");
	return cpsr;
}

static void irq_restaurar(unsigned int cpsr)
{
	asm volatile ("msr cpsr_c, %0" : : "r" (cpsr) : "memory");
}

void guardar_eventos(uint8_t ID_evento, uint32_t instante)
{
	unsigned int cpsr = irq_deshabilitar();

	pila[indice].id = ID_evento;
	pila[indice].instante = instante;

	indice++;
	if (indice == NUM_EVENTOS)
		indice = 0;		// circular: el evento 151 pisa al mas antiguo

	irq_restaurar(cpsr);
}
