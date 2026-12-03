/* Equipo: Daniel Mihailov, Diego Medina y Alba Serrano
 */

/* Expose mkstemp and fdopen on the Linux lab systems. */
#define _POSIX_C_SOURCE 200809L

#include "storage.h"

#include <ctype.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Version 1 stores four little-endian integers and four fixed strings. */
#define INTEGER_SIZE 4
#define STRINGS_OFFSET (4 * INTEGER_SIZE)
#define RECORD_SIZE (STRINGS_OFFSET + 4 * STRING_SIZE)

/* Text form of a MAC address, including its five separators. */
#define MAC_LENGTH 17

/* File signature with the format version in byte four (zero-based). */
static const unsigned char FILE_MAGIC[] = {'W', 'I', 'F', 'I', 1, 0, 0, 0};

/* Encode value as four little-endian bytes. */
static void encode_number(unsigned char bytes[INTEGER_SIZE], uint32_t value)
{
	size_t index;

	for (index = 0; index < INTEGER_SIZE; index++)
	{
		bytes[index] = (unsigned char)(value & 0xffU);
		value >>= 8;
	}
}

/* Decode four little-endian bytes. Return -1 if out of int range. */
static int decode_number(const unsigned char bytes[INTEGER_SIZE])
{
	uint32_t value = 0;
	size_t index;

	for (index = 0; index < INTEGER_SIZE; index++)
	{
		value |= (uint32_t)bytes[index] << (8 * index);
	}
	return value <= INT_MAX ? (int)value : -1;
}

/* Encode point and write one binary record. Return 1 on success. */
static int write_point(FILE *file, const struct access_point *point)
{
	unsigned char record[RECORD_SIZE] = {0};
	unsigned char *strings = &record[STRINGS_OFFSET];

	encode_number(record, (uint32_t)point->cell_id);
	encode_number(&record[INTEGER_SIZE], (uint32_t)point->channel);
	encode_number(&record[2 * INTEGER_SIZE], (uint32_t)point->quality);
	encode_number(&record[3 * INTEGER_SIZE], (uint32_t)point->quality_max);
	memcpy(strings, point->mac, strlen(point->mac));
	memcpy(&strings[STRING_SIZE], point->essid, strlen(point->essid));
	memcpy(&strings[2 * STRING_SIZE], point->mode, strlen(point->mode));
	memcpy(&strings[3 * STRING_SIZE], point->encryption,
		strlen(point->encryption));
	return fwrite(record, 1, sizeof(record), file) == sizeof(record);
}

/* Decode the fields in record. The caller validates the result. */
static struct access_point decode_point(const unsigned char record[RECORD_SIZE])
{
	struct access_point point;
	const unsigned char *strings = &record[STRINGS_OFFSET];

	point.cell_id = decode_number(record);
	point.channel = decode_number(&record[INTEGER_SIZE]);
	point.quality = decode_number(&record[2 * INTEGER_SIZE]);
	point.quality_max = decode_number(&record[3 * INTEGER_SIZE]);
	memcpy(point.mac, strings, STRING_SIZE);
	memcpy(point.essid, &strings[STRING_SIZE], STRING_SIZE);
	memcpy(point.mode, &strings[2 * STRING_SIZE], STRING_SIZE);
	memcpy(point.encryption, &strings[3 * STRING_SIZE], STRING_SIZE);
	return point;
}

/* Write the header and all observations in order. Return 1 on success. */
static int write_collection(FILE *file)
{
	const struct access_point_node *node;

	if (fwrite(FILE_MAGIC, 1, sizeof(FILE_MAGIC), file) != sizeof(FILE_MAGIC))
	{
		return 0;
	}
	for (node = collected.first; node != NULL; node = node->next)
	{
		if (!write_point(file, &node->point))
		{
			return 0;
		}
	}
	return 1;
}

/* Replace path only after the complete export has been written and closed. */
int storage_export(const char path[])
{
	/* mkstemp replaces the six Xs with a unique suffix beside path. */
	char temporary[STRING_SIZE + sizeof(".tmp.XXXXXX")];
	int length = snprintf(temporary, sizeof(temporary), "%s.tmp.XXXXXX", path);
	int descriptor;
	FILE *file;
	int written;

	if (length < 0 || (size_t)length >= sizeof(temporary))
	{
		return 0;
	}
	descriptor = mkstemp(temporary);
	if (descriptor < 0)
	{
		return 0;
	}
	file = fdopen(descriptor, "wb");
	if (file == NULL)
	{
		close(descriptor);
		remove(temporary);
		return 0;
	}
	written = write_collection(file);
	if (fclose(file) != 0 || !written || rename(temporary, path) != 0)
	{
		remove(temporary);
		return 0;
	}
	return 1;
}

/* Compare validated MAC addresses by hex digits, ignoring style. */
static int same_mac(const char first[], const char second[])
{
	size_t index;

	for (index = 0; index < MAC_LENGTH; index++)
	{
		if (index % 3 != 2 &&
			toupper((unsigned char)first[index]) !=
			toupper((unsigned char)second[index]))
		{
			return 0;
		}
	}
	return 1;
}

/* Return 1 if any observation in data has the given MAC address. */
static int contains_mac(const struct collection *data, const char mac[])
{
	const struct access_point_node *node;

	for (node = data->first; node != NULL; node = node->next)
	{
		if (same_mac(node->point.mac, mac))
		{
			return 1;
		}
	}
	return 0;
}

/* Validate records and stage only MAC addresses new to the session. */
static enum collect_status read_records(FILE *file, struct collection *batch)
{
	unsigned char record[RECORD_SIZE];
	struct access_point point;
	size_t size;

	while ((size = fread(record, 1, sizeof(record), file)) == sizeof(record))
	{
		point = decode_point(record);
		if (!collector_valid_point(&point))
		{
			return COLLECT_INVALID;
		}
		if (contains_mac(&collected, point.mac) ||
			contains_mac(batch, point.mac))
		{
			continue;
		}
		if (!collection_append(batch, point))
		{
			return COLLECT_NO_MEMORY;
		}
	}
	if (ferror(file))
	{
		return COLLECT_FILE_ERROR;
	}
	return size == 0 ? COLLECT_OK : COLLECT_INVALID;
}

/* Verify the versioned file header before reading any records. */
static enum collect_status read_collection(FILE *file, struct collection *batch)
{
	unsigned char magic[sizeof(FILE_MAGIC)];
	size_t size = fread(magic, 1, sizeof(magic), file);

	if (ferror(file))
	{
		return COLLECT_FILE_ERROR;
	}
	if (size == 0)
	{
		return COLLECT_EMPTY;
	}
	if (size != sizeof(magic) || memcmp(magic, FILE_MAGIC, sizeof(magic)) != 0)
	{
		return COLLECT_INVALID;
	}
	return read_records(file, batch);
}

/* Import a complete binary batch. Return its status and number added. */
struct collect_result storage_import(const char path[])
{
	struct collection batch = {0};
	struct collect_result result = {COLLECT_FILE_ERROR, 0};
	FILE *file = fopen(path, "rb");

	if (file == NULL)
	{
		return result;
	}
	result.status = read_collection(file, &batch);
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
