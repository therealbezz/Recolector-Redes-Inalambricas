/* Equipo: Daniel Mihailov, Diego Medina y Alba Serrano
 */

#ifndef STORAGE_H
/* Include guard for the binary storage interface. */
#define STORAGE_H

#include "collector.h"

/* Write the current collection to path. Return 1 on success. */
int storage_export(const char path[]);
/* Load new access points from path and return the status and count. */
struct collect_result storage_import(const char path[]);

#endif /* STORAGE_H */
