/* Equipo: Daniel Mihailov, Diego Medina y Alba Serrano
 */

#include "main.h"

#include <stdio.h>
#include "collector.h"
#include "input.h"
#include "menu.h"

/* Run the terminal application. Takes no parameters and returns 0. */
int main(void)
{
	int option;

	do
	{
		show_menu();
		option = input_number("Opcion elegida: ", 1, 10);
	} while (option >= 0 && run_option(option));
	collector_destroy();
	puts("Programa terminado.");
	return 0;
}
