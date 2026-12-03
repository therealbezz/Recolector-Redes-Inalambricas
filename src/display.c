/* Equipo: Daniel Mihailov, Diego Medina y Alba Serrano
 */

#include "display.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* A temporary link to an observation, used to sort the display. */
struct display_entry
{
	const struct access_point *point;
	struct display_entry *next;
};

/* Print the seven fields of point. Returns no value. */
static void display_point(const struct access_point *point)
{
	printf("Cell %d\n", point->cell_id);
	printf("Address: %s\n", point->mac);
	printf("ESSID:\"%s\"\n", point->essid);
	printf("Mode:%s\n", point->mode);
	printf("Channel:%d\n", point->channel);
	printf("Encryption key:%s\n", point->encryption);
	printf("Quality=%d/%d\n\n", point->quality, point->quality_max);
}

/* Print observations matching cell, or a message if absent. Returns no
 * value.
 */
void display_cell(int cell)
{
	const struct access_point_node *node;
	int found = 0;

	for (node = collected.first; node != NULL; node = node->next)
	{
		if (node->point.cell_id == cell)
		{
			display_point(&node->point);
			found = 1;
		}
	}
	if (!found)
	{
		printf("Error: la celda %d no ha sido recolectada.\n", cell);
	}
}

/* Print all observations in insertion order. Takes no parameters and
 * returns no value.
 */
void display_all(void)
{
	const struct access_point_node *node;

	if (collected.first == NULL)
	{
		puts("No hay celdas almacenadas.");
	}
	for (node = collected.first; node != NULL; node = node->next)
	{
		display_point(&node->point);
	}
}

/* Merge two quality-sorted lists of display entries. Prefer the earlier
 * half on ties to preserve collection order.
 */
static struct display_entry *merge_entries(struct display_entry *left,
	struct display_entry *right)
{
	struct display_entry merged = {0};
	struct display_entry *last = &merged;
	const struct access_point *a;
	const struct access_point *b;

	while (left != NULL && right != NULL)
	{
		a = left->point;
		b = right->point;
		if ((uintmax_t)a->quality * b->quality_max >=
			(uintmax_t)b->quality * a->quality_max)
		{
			last->next = left;
			left = left->next;
		}
		else
		{
			last->next = right;
			right = right->next;
		}
		last = last->next;
	}
	last->next = left != NULL ? left : right;
	return merged.next;
}

/* Split entries in half and return the merged, quality-sorted list. */
static struct display_entry *sort_entries(struct display_entry *entries)
{
	struct display_entry *middle;
	struct display_entry *fast;
	struct display_entry *right;

	if (entries == NULL || entries->next == NULL)
	{
		return entries;
	}
	middle = entries;
	fast = entries->next;
	while (fast != NULL && fast->next != NULL)
	{
		middle = middle->next;
		fast = fast->next->next;
	}
	right = middle->next;
	middle->next = NULL;
	return merge_entries(sort_entries(entries), sort_entries(right));
}

/* Free the temporary entries, printing their points if requested. */
static void finish_entries(struct display_entry *entries, int print)
{
	struct display_entry *next;

	while (entries != NULL)
	{
		if (print)
		{
			display_point(entries->point);
		}
		next = entries->next;
		free(entries);
		entries = next;
	}
}

/* Display observations by descending quality without changing the saved
 * order. Takes no parameters and returns no value.
 */
void display_sorted(void)
{
	struct display_entry entries = {0};
	struct display_entry *last = &entries;
	struct display_entry *entry;
	const struct access_point_node *node;

	if (collected.first == NULL)
	{
		display_all();
		return;
	}
	for (node = collected.first; node != NULL; node = node->next)
	{
		entry = malloc(sizeof(*entry));
		if (entry == NULL)
		{
			finish_entries(entries.next, 0);
			puts("Error: memoria insuficiente para ordenar.");
			return;
		}
		*entry = (struct display_entry){&node->point, NULL};
		last->next = entry;
		last = entry;
	}
	finish_entries(sort_entries(entries.next), 1);
}
