/* Equipo: Daniel Mihailov, Diego Medina y Alba Serrano
 */

#ifndef COLLECTOR_H
/* Include guard for the collector interface. */
#define COLLECTOR_H

#include <stddef.h>

/* String buffer capacity, including the terminating null character. */
#define STRING_SIZE 80
/* Inclusive limits for the supplied cell identifiers. */
#define MIN_CELL 1
#define MAX_CELL 21

/* The seven required fields; quality consists of two integers. */
struct access_point
{
	int cell_id;
	char mac[STRING_SIZE];
	char essid[STRING_SIZE];
	char mode[STRING_SIZE];
	char encryption[STRING_SIZE];
	int channel;
	int quality;
	int quality_max;
};

/* A saved observation and the link to the next observation. */
struct access_point_node
{
	struct access_point point;
	struct access_point_node *next;
};

/* Singly linked observations in insertion order, with a tail for appends. */
struct collection
{
	struct access_point_node *first;
	struct access_point_node *last;
	size_t count;
};

/* Collection outcomes; failures leave saved observations unchanged. */
enum collect_status
{
	COLLECT_OK,
	COLLECT_FILE_ERROR,
	COLLECT_INVALID,
	COLLECT_EMPTY,
	COLLECT_NO_MEMORY
};

/* Result of a collection attempt. The count is zero on failure. */
struct collect_result
{
	enum collect_status status;
	size_t added;
};

/* Observations retained for the current application session. */
extern struct collection collected;

/* Release all session observations. */
void collector_destroy(void);

/* Load the file at path for cell and return the collection result. */
struct collect_result collector_collect(int cell, const char path[]);

/* Append a copy of point to data. Return 0 if allocation fails. */
int collection_append(struct collection *data, struct access_point point);
/* Free the nodes owned by data and reset the list. */
void collection_clear(struct collection *data);
/* Transfer the nodes in batch to the session and empty batch. */
void collector_add_batch(struct collection *batch);
/* Validate all fields of a decoded record. Return 1 if valid. */
int collector_valid_point(const struct access_point *point);

#endif /* COLLECTOR_H */
