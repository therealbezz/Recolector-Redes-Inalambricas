/* Equipo: Daniel Mihailov, Diego Medina y Alba Serrano
 */

#include "menu.h"

#include <stdio.h>
#include "collector.h"
#include "display.h"
#include "input.h"
#include "storage.h"

/* Print the seven Entrega 3 menu options. Takes no parameters and returns no
 * value.
 */
void show_menu(void)
{
	puts("\n[2026] SUCEM S.L. Recolector de redes inalambricas");
	puts("[ 1] wificollector_quit");
	puts("[ 2] wificollector_collect");
	puts("[ 6] wificollector_sort");
	puts("[ 7] wificollector_export");
	puts("[ 8] wificollector_import");
	puts("[ 9] wificollector_display");
	puts("[10] wificollector_display_all");
}

/* Print the collection status and the number added. Returns no value. */
static void report_collection(struct collect_result result)
{
	switch (result.status)
	{
		case COLLECT_OK:
			printf("Se han agregado %zu puntos de acceso.\n", result.added);
			break;
		case COLLECT_FILE_ERROR:
			puts("Error al abrir, leer o cerrar el fichero.");
			break;
		case COLLECT_INVALID:
			puts("Error: el fichero contiene datos invalidos.");
			break;
		case COLLECT_EMPTY:
			puts("Error: el fichero no contiene puntos de acceso.");
			break;
		case COLLECT_NO_MEMORY:
			puts("Error: memoria insuficiente para cargar los datos.");
			break;
	}
}

/* Prompt for cells and collect them. Takes no parameters. Returns 1 to
 * continue or 0 at end of input.
 */
static int wificollector_collect(void)
{
	char path[STRING_SIZE];
	int cell;
	int again;

	do
	{
		cell = input_number("Que celda quiere recolectar? (1 - 21): ",
			MIN_CELL, MAX_CELL);
		if (cell < 0)
		{
			return 0;
		}
		snprintf(path, sizeof(path), "cells/info_cell_%d.txt", cell);
		report_collection(collector_collect(cell, path));
		again = input_confirm("Desea anadir otro punto de acceso? [s/N]: ");
		if (again < 0)
		{
			return 0;
		}
	} while (again);
	return 1;
}

/* Prompt for a path and write the binary collection. Return 0 on EOF. */
static int wificollector_export(void)
{
	char path[STRING_SIZE];

	if (!input_filename("Indique el nombre del fichero: ", path))
	{
		return 0;
	}
	if (storage_export(path))
	{
		puts("Datos exportados correctamente.");
	}
	else
	{
		puts("Error al escribir el fichero de exportacion.");
	}
	return 1;
}

/* Prompt for a binary file and add its new points. Return 0 on EOF. */
static int wificollector_import(void)
{
	char path[STRING_SIZE];

	if (!input_filename("Indique el nombre del fichero: ", path))
	{
		return 0;
	}
	report_collection(storage_import(path));
	return 1;
}

/* Prompt for cells and display them. Takes no parameters. Returns 1 to
 * continue or 0 at end of input.
 */
static int wificollector_display(void)
{
	int cell;
	int again;

	do
	{
		cell = input_number("Indique el numero de la celda (1 - 21): ",
			MIN_CELL, MAX_CELL);
		if (cell < 0)
		{
			return 0;
		}
		display_cell(cell);
		again = input_confirm("Desea imprimir otra celda? [s/N]: ");
		if (again < 0)
		{
			return 0;
		}
	} while (again);
	return 1;
}

/* Dispatch the selected option. Returns 1 to continue or 0 on confirmed
 * quit or end of input.
 */
int run_option(int option)
{
	int quit;

	switch (option)
	{
		case 1:
			quit = input_confirm("Esta seguro de que desea salir? [s/N]: ");
			return quit == 0;
		case 2:
			return wificollector_collect();
		case 6:
			display_sorted();
			break;
		case 7:
			return wificollector_export();
		case 8:
			return wificollector_import();
		case 9:
			return wificollector_display();
		case 10:
			display_all();
			break;
		default:
			puts("Opcion no disponible. Elija 1, 2, 6, 7, 8, 9 o 10.");
	}
	return 1;
}
