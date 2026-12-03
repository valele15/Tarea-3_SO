# Tarea N.º 3 – Sistemas Operativos
## Simulación de mecanismos de asignación de archivos
## Integrante 1: Valentina Mella
## Integrante 2:Paulette Saavedra
**Universidad Diego Portales**  
**Asignatura:** Sistemas Operativos  
**Lenguaje:** C  
**Estándar:** C17
---

## 1. Descripción de la tarea

El objetivo de esta tarea es desarrollar una simulación de los mecanismos de asignación de archivos utilizados por los sistemas operativos para administrar el almacenamiento secundario.

Para realizar esta simulación se implementaron tres mecanismos de asignación: contigua, enlazada e indexada. Cada uno presenta una forma diferente de organizar los bloques del disco, lo que influye en el espacio utilizado, la fragmentación y el costo de acceso a los datos.

El programa permite ingresar las características del disco, seleccionar el mecanismo de asignación y establecer un rango de tamaños para los archivos que se generarán aleatoriamente.

Durante la ejecución se simulan operaciones de creación, acceso y eliminación de archivos, manteniendo un registro de los bloques libres y ocupados. Finalmente, se presentan estadísticas que permiten observar el comportamiento del mecanismo seleccionado.

---

## 2. Compilación y ejecución

### 2.1. Requisitos

Para compilar y ejecutar el programa se necesita:

- Sistema operativo UNIX o Linux.
- Compilador GCC.
- Compatibilidad con el estándar C17.
- Terminal para ingresar los parámetros y visualizar los resultados.

### 2.2. Compilación

Desde la terminal, ubicándose en el directorio donde se encuentra el archivo `sim.c`, se debe ejecutar:

```bash
gcc -Wall -Wextra -std=c17 sim.c -o sim -lpthread
```

Las opciones utilizadas son:

- `-Wall`: activa advertencias del compilador.
- `-Wextra`: activa advertencias adicionales.
- `-std=c17`: utiliza el estándar C17.
- `-o sim`: establece el nombre del archivo ejecutable.
- `-lpthread`: enlaza la biblioteca POSIX Threads, siguiendo el comando solicitado en la rúbrica.

### 2.3. Ejecución

Una vez compilado, se ejecuta mediante:

```bash
./sim
```

El programa solicita los parámetros directamente por pantalla, por lo que no es necesario ingresar argumentos al momento de ejecutarlo.

---

## 3. Parámetros de entrada y validaciones

Al iniciar el programa se solicitan cinco parámetros:

| Parámetro | Descripción |
|---|---|
| Tamaño del disco (MB) | Capacidad total del disco simulado. |
| Tamaño del bloque (KB) | Tamaño de cada bloque del disco. |
| Mecanismo | Tipo de asignación que se utilizará. |
| Tamaño mínimo (KB) | Tamaño mínimo de los archivos generados. |
| Tamaño máximo (KB) | Tamaño máximo de los archivos generados. |

### 3.1. Selección del mecanismo

El mecanismo se selecciona mediante un número:

1. Asignación contigua.
2. Asignación enlazada.
3. Asignación indexada.

### 3.2. Validaciones

El programa incorpora validaciones para evitar el ingreso de parámetros incorrectos:

- El tamaño del disco debe ser un número entero positivo.
- El tamaño del bloque debe ser mayor que cero.
- El tamaño del bloque debe dividir exactamente el tamaño total del disco.
- El mecanismo seleccionado debe corresponder a una de las tres opciones disponibles.
- El tamaño mínimo del archivo debe ser mayor que cero.
- El tamaño máximo debe ser mayor o igual al mínimo.
- Los tamaños de los archivos no pueden superar la capacidad total del disco.

La cantidad total de bloques se calcula mediante:

$$
N_{\text{bloques}} =
\frac{T_{\text{disco}}\times1024}{T_{\text{bloque}}}
$$

Donde el tamaño del disco se convierte de MB a KB.

---

## 4. Funcionamiento de los mecanismos de asignación

Para representar el disco se utiliza un arreglo de enteros, donde cada posición corresponde a un bloque físico.

- El valor `-1` representa un bloque libre.
- Los demás valores representan el identificador del archivo que ocupa el bloque.

Además, se utiliza una estructura llamada `Archivo`, que mantiene información de cada archivo creado, como su identificador, tamaño, cantidad de bloques de datos y ubicaciones físicas.

### 4.1. Asignación contigua

En este mecanismo, todos los bloques correspondientes a un archivo deben encontrarse en posiciones consecutivas del disco.

Para encontrar espacio se utiliza el algoritmo **First Fit**, que recorre el disco desde el comienzo y selecciona el primer espacio consecutivo que tenga capacidad suficiente.

La cantidad de bloques necesarios se calcula mediante:

$$
N = \left\lceil\frac{T}{B}\right\rceil
$$

Donde:

- `T`: tamaño del archivo en KB.
- `B`: tamaño de cada bloque en KB.
- `N`: cantidad de bloques necesarios.

**Overhead:** no se utilizan bloques adicionales para punteros o índices, ya que la información se almacena de manera consecutiva.

**Costo de acceso:**

$$
C=1
$$

Se considera un acceso para localizar el bloque solicitado, debido a que se conoce la posición inicial del archivo y sus bloques se encuentran consecutivamente.

**Fragmentación:** este mecanismo puede presentar fragmentación externa cuando existen bloques libres, pero no se encuentran juntos en una cantidad suficiente para almacenar un nuevo archivo.

**Alternativa considerada:** se pudo utilizar Best Fit, que selecciona el espacio libre más pequeño que permita almacenar el archivo. Sin embargo, se eligió First Fit porque permite realizar una búsqueda secuencial sencilla y directa, sin necesitar estructuras adicionales para organizar los espacios disponibles.

### 4.2. Asignación enlazada

En este mecanismo, los bloques de un archivo pueden encontrarse en diferentes posiciones físicas del disco.

Cada bloque reserva 4 bytes para almacenar el puntero que permite enlazarlo con el siguiente bloque. Por esta razón, no toda la capacidad del bloque está disponible para almacenar datos.

El espacio útil de cada bloque se calcula mediante:

$$
U=B\times1024-4
$$

La cantidad de bloques necesarios se obtiene mediante:

$$
N=\left\lceil\frac{T\times1024}{U}\right\rceil
$$

Donde:

- `B`: tamaño del bloque en KB.
- `T`: tamaño del archivo en KB.
- `U`: espacio útil de cada bloque en bytes.

**Overhead:** cada bloque reserva 4 bytes para almacenar el puntero al siguiente bloque.

**Costo de acceso:**

$$
C=k+1
$$

Donde `k` corresponde al índice del bloque lógico solicitado, comenzando desde cero.

Para acceder a un bloque es necesario recorrer los bloques anteriores de la cadena.

**Alternativa considerada:** se pudo utilizar una tabla externa de asignación de archivos (FAT), donde se mantienen las referencias entre bloques. Sin embargo, se optó por mantener el seguimiento de las posiciones físicas mediante los arreglos asociados a cada archivo, considerando igualmente los 4 bytes destinados al puntero.

### 4.3. Asignación indexada

En este mecanismo, los bloques índice almacenan las referencias a los bloques de datos de cada archivo.

Cada referencia ocupa 4 bytes y se reserva una referencia adicional para enlazar otro bloque índice cuando sea necesario.

La cantidad de referencias disponibles para bloques de datos se calcula mediante:

$$
P=\left\lfloor\frac{B\times1024}{4}\right\rfloor-1
$$

La cantidad de bloques de datos es:

$$
N_{\text{datos}}=\left\lceil\frac{T}{B}\right\rceil
$$

La cantidad de bloques índice necesarios es:

$$
N_{\text{índice}}=
\left\lceil\frac{N_{\text{datos}}}{P}\right\rceil
$$

Por lo tanto, el espacio total reservado considera tanto los bloques de datos como los bloques índice.

**Overhead:** se utilizan bloques índice adicionales para almacenar las referencias a los bloques de datos. Cada bloque índice reserva una referencia para enlazar el siguiente índice.

**Costo de acceso:**

$$
C=\left\lfloor\frac{k}{P}\right\rfloor+2
$$

Donde:

- `k`: índice del bloque lógico solicitado.
- `P`: cantidad de referencias a datos por bloque índice.

El costo considera el recorrido de los bloques índice necesarios y el acceso al bloque de datos.

**Alternativa considerada:** se pudo utilizar un único bloque índice por archivo. Sin embargo, se eligió permitir múltiples bloques índice enlazados, para poder administrar archivos que necesiten más referencias de las que caben en un solo bloque índice.

---

## 5. Decisiones de diseño y alternativas consideradas

Durante el desarrollo se tomaron distintas decisiones para facilitar la implementación y representar los mecanismos de asignación solicitados.

### 5.1. Representación del disco mediante un arreglo

Se eligió utilizar un arreglo de enteros para representar los bloques del disco.

Otra alternativa era utilizar un mapa de bits (Bitmap), donde cada posición indica si un bloque está libre u ocupado. Sin embargo, se prefirió el arreglo de identificadores porque permite conocer directamente qué archivo utiliza cada bloque y facilita su liberación cuando se elimina un archivo.

### 5.2. Uso de First Fit

Para la asignación contigua se eligió First Fit en lugar de Best Fit.

Se consideró que First Fit era suficiente para la simulación, ya que permite encontrar el primer espacio consecutivo disponible mediante un recorrido del arreglo del disco.

### 5.3. Punteros de 4 bytes

Para la asignación enlazada se definió que cada puntero ocupa 4 bytes.

De esta manera, el cálculo de bloques considera el espacio utilizado por las referencias y no solamente el espacio destinado a los datos.

### 5.4. Bloques índice enlazados

Para la asignación indexada se decidió permitir la utilización de varios bloques índice.

Esto evita limitar la cantidad de bloques de datos que puede administrar un archivo a la capacidad de un único bloque índice.

### 5.5. Simulación mediante un solo hilo

Se decidió realizar la simulación utilizando un solo hilo de ejecución y la función `sleep(1)` para controlar el paso del tiempo.

Esta alternativa permite controlar los eventos periódicos mediante un contador de segundos, sin necesidad de implementar sincronización entre diferentes hilos.

Se consideró suficiente porque la tarea solicita simular operaciones de almacenamiento y no exige concurrencia entre procesos o hilos.

### 5.6. Cálculo de fragmentación externa

Para medir la fragmentación externa se utiliza la siguiente fórmula:

$$
FE=\left(1-\frac{H_{\text{mayor}}}{H_{\text{libres}}}\right)\times100
$$

Donde:

- `H_mayor`: cantidad de bloques del mayor espacio libre consecutivo.
- `H_libres`: cantidad total de bloques libres.

También se registra la cantidad de espacios libres separados y el tamaño del mayor espacio disponible.

### 5.7. Administración dinámica de memoria

Se utilizan las funciones `malloc()`, `realloc()` y `free()` para administrar dinámicamente la memoria asociada a los archivos y sus bloques.

Se eligió esta alternativa porque la cantidad de archivos cambia durante la simulación, por lo que no resulta conveniente establecer una cantidad fija de archivos desde el inicio.

### 5.8. Organización del código

El código se organizó en funciones para separar las diferentes responsabilidades:

- Lectura y validación de parámetros.
- Administración y búsqueda de bloques.
- Creación de archivos según el mecanismo seleccionado.
- Eliminación de archivos.
- Acceso a posiciones lógicas.
- Cálculo de fragmentación y utilización.
- Ejecución de la simulación y presentación de estadísticas.

Esta organización permite identificar más fácilmente cada parte del programa y mantener separada la lógica de los tres mecanismos.

---

## 6. Parámetros sugeridos para reproducir las pruebas del video

Para realizar las pruebas de demostración se utilizan los siguientes parámetros sugeridos:

| Parámetro | Valor |
|---|---:|
| Tamaño del disco | 1 MB |
| Tamaño del bloque | 4 KB |
| Tamaño mínimo de archivo | 40 KB |
| Tamaño máximo de archivo | 64 KB |

Además, se debe seleccionar el mecanismo que se desea demostrar:

1. Contigua.
2. Enlazada.
3. Indexada.

Se recomienda ejecutar el programa por separado para cada mecanismo, utilizando los mismos parámetros, de manera que sea posible observar las diferencias en la asignación de bloques, el costo de acceso y la fragmentación.

Como los tamaños de los archivos se generan aleatoriamente, los resultados pueden variar entre ejecuciones.

La simulación finaliza cuando no existe espacio suficiente para crear un nuevo archivo o cuando la fragmentación externa impide realizar una asignación contigua.


---

## Video de demostración

**Enlace al video:** https://drive.google.com/drive/folders/1xYsgp2G0bBxLUNv-yTasSyyR9mYOOggL?usp=sharing

El video presenta la ejecución del programa, los mecanismos de asignación implementados y las funcionalidades solicitadas en el enunciado, respetando la duración máxima de 12 minutos.
