/* Equipo: Daniel Mihailov, Diego Medina y Alba Serrano
 */

#include "collector.h"
#include "input.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Field positions also identify bits in the per-record presence mask. */
enum field_id
{
	FIELD_CELL,
	FIELD_MAC,
	FIELD_ESSID,
	FIELD_MODE,
	FIELD_CHANNEL,
	FIELD_ENCRYPTION,
	FIELD_QUALITY,
	FIELD_COUNT
};

/* Required fields must occur exactly once in each access-point record. */
#define ALL_FIELDS ((1U << FIELD_COUNT) - 1U)

/* A record under construction is not yet part of the temporary batch. */
struct pending_record
{
	struct access_point point;
	unsigned int fields;
};

/* Dynamic storage for successfully collected observations. */
struct collection collected = {0};

/* Append point to data, returning 0 if the node cannot be allocated. */
int collection_append(struct collection *data, struct access_point point)
{
	struct access_point_node *node = malloc(sizeof(*node));

	if (node == NULL)
	{
		return 0;
	}
	*node = (struct access_point_node){point, NULL};
	if (data->last == NULL)
	{
		data->first = node;
	}
	else
	{
		data->last->next = node;
	}
	data->last = node;
	data->count++;
	return 1;
}

/* Free and reset data. Returns no value. */
void collection_clear(struct collection *data)
{
	struct access_point_node *node;

	while (data->first != NULL)
	{
		node = data->first;
		data->first = node->next;
		free(node);
	}
	*data = (struct collection){0};
}

/* Free the session's list. Takes no parameters and returns no value. */
void collector_destroy(void)
{
	collection_clear(&collected);
}

/* Append the entire batch to the session and transfer ownership. */
void collector_add_batch(struct collection *batch)
{
	if (batch->first == NULL)
	{
		return;
	}
	if (collected.last == NULL)
	{
		collected.first = batch->first;
	}
	else
	{
		collected.last->next = batch->first;
	}
	collected.last = batch->last;
	collected.count += batch->count;
	*batch = (struct collection){0};
}

/* Return the index after the digits in text starting at index. */
static size_t digit_end(const char text[], size_t index)
{
	while (isdigit((unsigned char)text[index]))
	{
		index++;
	}
	return index;
}

/* Parse text at index up to the required delimiter, or return -1. */
static int parse_natural(const char text[], size_t index, char delimiter)
{
	size_t end = digit_end(text, index);
	long number;

	if (end == index || text[end] != delimiter)
	{
		return -1;
	}
	errno = 0;
	number = strtol(&text[index], NULL, 10);
	if (errno == ERANGE || number > INT_MAX)
	{
		return -1;
	}
	return (int)number;
}

/* Check the MAC address in text. Returns 1 if valid or 0 otherwise. */
static int valid_mac(const char text[])
{
	size_t index;
	char separator;

	if (strlen(text) != 17)
	{
		return 0;
	}
	separator = text[2];
	if (separator != ':' && separator != '-')
	{
		return 0;
	}
	for (index = 0; index < 17; index++)
	{
		if (index % 3 == 2)
		{
			if (text[index] != separator)
			{
				return 0;
			}
		}
		else if (!isxdigit((unsigned char)text[index]))
		{
			return 0;
		}
	}
	return 1;
}

/* Check text against the supported modes. Returns 1 if valid or 0
 * otherwise.
 */
static int valid_mode(const char text[])
{
	/* Accepted names are retained as text for printing without conversion. */
	static const char modes[][STRING_SIZE] =
	{
		"Auto", "Ad-Hoc", "Managed", "Master", "Repeater", "Secondary",
		"Monitor", "Unknown"
	};
	size_t index;

	for (index = 0; index < sizeof(modes) / sizeof(modes[0]); index++)
	{
		if (strcmp(text, modes[index]) == 0)
		{
			return 1;
		}
	}
	return 0;
}

/* Return 1 if text specifies a supported encryption state. */
static int valid_encryption(const char text[])
{
	return strcmp(text, "on") == 0 || strcmp(text, "off") == 0;
}

/* Return 1 if quality and maximum form a valid quality ratio. */
static int valid_quality(int quality, int maximum)
{
	return quality >= 0 && maximum > 0 && quality <= maximum;
}

/* Check a decoded record, including termination of its fixed-size strings. */
int collector_valid_point(const struct access_point *point)
{
	return point->cell_id >= MIN_CELL && point->cell_id <= MAX_CELL &&
		point->channel >= 0 &&
		valid_quality(point->quality, point->quality_max) &&
		memchr(point->mac, '\0', STRING_SIZE) != NULL &&
		memchr(point->essid, '\0', STRING_SIZE) != NULL &&
		memchr(point->mode, '\0', STRING_SIZE) != NULL &&
		memchr(point->encryption, '\0', STRING_SIZE) != NULL &&
		valid_mac(point->mac) && strpbrk(point->essid, "\"\n") == NULL &&
		valid_mode(point->mode) && valid_encryption(point->encryption);
}

/* Copy the quoted ESSID from text to output without its surrounding quotes.
 * Returns 1 on success or 0 for invalid text.
 */
static int parse_essid(const char text[], char output[STRING_SIZE])
{
	size_t length = strlen(text);

	if (length < 2 || text[0] != '"' || text[length - 1] != '"')
	{
		return 0;
	}
	if (length - 2 >= STRING_SIZE ||
		memchr(&text[1], '"', length - 2) != NULL)
	{
		return 0;
	}
	memcpy(output, &text[1], length - 2);
	output[length - 2] = '\0';
	return 1;
}

/* Parse the quality ratio in value into point.
 * Return 1 for a valid ratio or 0 for invalid input.
 */
static int parse_quality(const char value[], struct access_point *point)
{
	size_t separator;

	point->quality = parse_natural(value, 0, '/');
	if (point->quality < 0)
	{
		return 0;
	}
	separator = digit_end(value, 0);
	point->quality_max = parse_natural(value, separator + 1, '\0');
	return valid_quality(point->quality, point->quality_max);
}

/* Decode field into point using value and the expected cell.
 * Return the updated point, with cell_id set to zero on invalid input.
 */
static struct access_point parse_field(struct access_point point,
	enum field_id field, const char value[], int cell)
{
	switch (field)
	{
		case FIELD_CELL:
			if (parse_natural(value, 0, '\0') != cell)
			{
				break;
			}
			point.cell_id = cell;
			return point;
		case FIELD_MAC:
			if (!valid_mac(value))
			{
				break;
			}
			strcpy(point.mac, value);
			return point;
		case FIELD_ESSID:
			if (parse_essid(value, point.essid))
			{
				return point;
			}
			break;
		case FIELD_MODE:
			if (!valid_mode(value))
			{
				break;
			}
			strcpy(point.mode, value);
			return point;
		case FIELD_CHANNEL:
			point.channel = parse_natural(value, 0, '\0');
			if (point.channel >= 0)
			{
				return point;
			}
			break;
		case FIELD_ENCRYPTION:
			if (!valid_encryption(value))
			{
				break;
			}
			strcpy(point.encryption, value);
			return point;
		case FIELD_QUALITY:
			if (parse_quality(value, &point))
			{
				return point;
			}
			break;
		default:
			break;
	}
	point.cell_id = 0;
	return point;
}

/* Read line into pending for the expected cell. Returns the updated record
 * with cell_id set to zero on invalid input.
 */
static struct pending_record read_field(struct pending_record pending,
	const char line[],
	int cell)
{
	/* Labels are indexed in the same order as enum field_id. */
	static const char labels[FIELD_COUNT][STRING_SIZE] =
	{
		"Cell ", "Address:", "ESSID:", "Mode:", "Channel:",
		"Encryption key:", "Quality="
	};
	enum field_id field;
	size_t length;

	unsigned int bit;

	for (field = FIELD_CELL; field < FIELD_COUNT; field++)
	{
		length = strlen(labels[field]);
		if (strncmp(line, labels[field], length) != 0)
		{
			continue;
		}
		bit = 1U << field;
		if ((pending.fields & bit) != 0 ||
			(field != FIELD_CELL && pending.fields == 0))
		{
			pending.point.cell_id = 0;
			return pending;
		}
		while (line[length] == ' ' || line[length] == '\t')
		{
			length++;
		}
		pending.point = parse_field(pending.point, field, &line[length], cell);
		pending.fields |= bit;
		return pending;
	}
	if (strncmp(line, "Frequency:", 10) != 0 &&
		strncmp(line, "Signal level=", 13) != 0)
	{
		pending.point.cell_id = 0;
	}
	return pending;
}

/* Parse records from file for cell into the temporary batch.
 * Return the collection status. The caller owns the batch storage.
 */
static enum collect_status read_batch(FILE *file, int cell,
	struct collection *batch)
{
	struct pending_record pending = {0};
	char line[STRING_SIZE];
	size_t length;
	enum line_status line_result;

	for (;;)
	{
		line_result = input_read_line(file, line);
		if (line_result == LINE_ERROR || line_result == LINE_LONG)
		{
			return line_result == LINE_ERROR ?
				COLLECT_FILE_ERROR : COLLECT_INVALID;
		}
		length = line_result == LINE_OK ? strlen(line) : 0;
		while (length > 0 && isspace((unsigned char)line[length - 1]))
		{
			line[--length] = '\0';
		}
		if (pending.fields != 0 &&
			(line_result == LINE_END || strncmp(line, "Cell ", 5) == 0))
		{
			if (pending.fields != ALL_FIELDS)
			{
				return COLLECT_INVALID;
			}
			if (!collection_append(batch, pending.point))
			{
				return COLLECT_NO_MEMORY;
			}
			pending = (struct pending_record){0};
		}
		if (line_result == LINE_END)
		{
			return batch->count == 0 ? COLLECT_EMPTY : COLLECT_OK;
		}
		if (length == 0)
		{
			continue;
		}
		pending = read_field(pending, line, cell);
		if (pending.point.cell_id == 0)
		{
			return COLLECT_INVALID;
		}
	}
}

/* Validate the requested cell file and append its records as one batch.
 * Return the status and number added. On failure, keep existing observations.
 */
struct collect_result collector_collect(int cell, const char path[])
{
	struct collection batch = {0};
	struct collect_result result = {COLLECT_INVALID, 0};
	FILE *file;

	if (cell < MIN_CELL || cell > MAX_CELL)
	{
		return result;
	}
	file = fopen(path, "r");
	if (file == NULL)
	{
		return (struct collect_result){COLLECT_FILE_ERROR, 0};
	}
	result.status = read_batch(file, cell, &batch);
	if (fclose(file) != 0)
	{
		result.status = COLLECT_FILE_ERROR;
	}
	if (result.status == COLLECT_OK)
	{
		result.added = batch.count;
		collector_add_batch(&batch);
	}
	collection_clear(&batch);
	return result;
}
