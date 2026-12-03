# Recolector-Redes-Inalambricas


Readme del programa

## Entrega 3

Recolector de redes inalambricas en C. Ejecutar desde la raiz del proyecto:

```sh
make
./main
```

Requiere GCC y Make en Linux (laboratorio UC3M, maquina virtual o WSL).
El Makefile usa `-std=c11 -Wall -Wextra -pedantic`. No requiere bibliotecas
externas. Python 3 solo es necesario para el empaquetado:

```sh
make package
make clean
```

El ZIP se genera en `dist/entrega3_wifi.zip`. Contiene una carpeta
`entrega3_wifi/` con fuentes, cabeceras, Makefile, este README y los 21
ficheros originales de entrada. No incluye `.git`, objetos
ni ejecutables. Descomprimir, entrar en esa carpeta y ejecutar `make`.

### Operaciones

| Opcion | Operacion | Comportamiento |
| --- | --- | --- |
| 1 | wificollector_quit | Confirmar con `s`; `N` vuelve al menu |
| 2 | wificollector_collect | Leer todos los puntos de una celda 1-21 |
| 6 | wificollector_sort | Mostrar los puntos por calidad decreciente |
| 7 | wificollector_export | Guardar todos los puntos en un fichero binario |
| 8 | wificollector_import | Añadir puntos de un fichero binario y omitir MAC ya conocidas |
| 9 | wificollector_display | Mostrar todos los puntos de una celda guardada |
| 10 | wificollector_display_all | Mostrar todo en orden de recoleccion |

Las confirmaciones aceptan exactamente `s` o `N`. Se repiten las preguntas
tras entradas inválidas. El fin de entrada termina el programa limpiamente.

### Datos y decisiones

- Los puntos se guardan en una lista simplemente enlazada, en orden de
  inserción. Se libera toda la memoria al salir, incluso al terminar la entrada.
- Cada cadena tiene 80 posiciones: 79 caracteres mas el terminador nulo.
- Los ficheros se buscan en `cells/info_cell_N.txt`, con N entre 1 y 21.
- Cada bloque `Cell` es un punto de acceso independiente. Los 21 ficheros
  originales contienen 47 puntos de acceso en total.
- Se guardan celda, MAC, ESSID, modo, canal, cifrado y calidad (dos enteros).
  Frequency y Signal level se ignoran; no se limita el canal a 1-14.
- Volver a recolectar una celda agrega sus observaciones de nuevo. Los datos se
  guardan en disco mediante la opción 7.
- Los ficheros de celdas y las importaciones se validan completos en listas
  temporales antes de añadir sus datos a la colección.
  Un error de formato, fichero vacio, fallo de E/S o falta de memoria
  deja todos los datos anteriores intactos.
- La importación compara direcciones MAC sin distinguir mayúsculas o
  minúsculas ni los separadores `:` y `-`. Una MAC presente en varias celdas
  identifica el mismo punto de acceso. Se conserva el registro que ya está
  en memoria, o el primero del fichero si la MAC es nueva.
- La exportación escribe todas las observaciones en orden de inserción y
  sustituye el fichero de destino una vez escrita la copia completa. Un
  fichero válido exportado desde una colección vacía contiene la cabecera.
- Una celda no recolectada produce un mensaje de error y ofrece imprimir
  otra; una coleccion vacia muestra un mensaje informativo.
- La opcion 6 compara la fraccion de calidad actual sobre maxima. Conserva
  el orden de recoleccion en los empates y en las opciones 9 y 10.

### Modulos e interfaces

- `src/main.c`: punto de entrada y bucle principal.
- `src/menu.c` y `include/menu.h`: menu, despacho y preguntas de cada operacion.
- `src/input.c` y `include/input.h`: lectura de líneas, enteros, nombres de
  fichero y confirmaciones.
- `src/collector.c` y `include/collector.h`: datos, validacion y recoleccion.
  `collector_collect(cell, path)` devuelve el estado y el numero agregado.
- `src/display.c` y `include/display.h`: salida de una celda o de toda la coleccion.
- `src/storage.c` y `include/storage.h`: exportación e importación binarias.

El recolector gestiona la memoria de las listas y devuelve por valor el
resultado de cada carga. La lectura usa `FILE *` de la biblioteca estandar.

### Formato binario

La cabecera tiene ocho bytes (`WIFI`, versión `1` y tres bytes cero). Cada
registro contiene cuatro enteros de 32 bits en orden *little-endian* (celda,
canal, calidad actual y calidad máxima), seguidos de cuatro campos de 80 bytes
(MAC, ESSID, modo y cifrado), con terminación y relleno de bytes cero. Los
registros se leen hasta el fin del fichero. El formato es independiente del
relleno que el compilador aplique a las estructuras de C.

### Integrantes del equipo

- Daniel Mihailov
- Diego Medina
- Alba Serrano
