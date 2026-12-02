#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef enum { CONTIGUA = 1, ENLAZADA = 2, INDEXADA = 3 } Mecanismo;

typedef struct {
    long disco_mb;
    long bloque_kb;
    Mecanismo mec;
    long min_kb, max_kb;
    long total_bloques;
} Config;

/* Un archivo: sirve para los 3 mecanismos */
typedef struct {
    int   id;
    long  tam_kb;
    long  n_datos;     /* bloques de datos */
    long *bloques;     /* bloques[k] = bloque fisico del bloque logico k */
    long  n_idx;       /* bloques indice (solo indexada) */
    long *indices;     /* bloques fisicos de los indices (solo indexada) */
    int   activo;      /* 1 = existe, 0 = eliminado */
} Archivo;




#define LIBRE -1
#define PUNTERO_BYTES 4   /* cada bloque enlazado guarda un puntero de 4 bytes*/
#define OK            0
#define SIN_ESPACIO  -1   /* no hay bloques libres suficientes */
#define FRAGMENTADO  -2   /* hay espacio total pero no contiguo */

static int *disco = NULL;          /* disco[i] = id del archivo, o LIBRE */
static Archivo *archivos = NULL;   /* tabla de archivos (id = posicion) */
static int n_archivos = 0, cap_archivos = 0;
static int creados = 0, eliminados = 0;
static long total_accesos = 0;   /* suma de accesos de todas las consultas */
static long n_consultas = 0;




/* ---------- Entrada y validacion (Paso 1) ---------- */
static long leer_long(const char *msg, long min, long max) {
    char buf[64];
    char *fin;
    for (;;) {
        printf("%s", msg);
        if (!fgets(buf, sizeof buf, stdin)) exit(1);
        long v = strtol(buf, &fin, 10);
        if (fin == buf || (*fin != '\n' && *fin != '\0')) {
            printf("  Entrada invalida, ingrese un numero entero.\n");
        } else if (v < min || v > max) {
            printf("  Valor fuera de rango [%ld, %ld].\n", min, max);
        } else {
            return v;
        }
    }
}

static void leer_config(Config *c) {
    c->disco_mb = leer_long("Tamano del disco (MB): ", 1, 1048576);
    long disco_kb = c->disco_mb * 1024;
    for (;;) {
        c->bloque_kb = leer_long("Tamano del bloque (KB): ", 1, disco_kb);
        if (disco_kb % c->bloque_kb == 0) break;
        printf("  El bloque debe dividir exactamente al disco (%ld KB).\n", disco_kb);
    }
    c->total_bloques = disco_kb / c->bloque_kb;
    c->mec = (Mecanismo)leer_long(
        "Mecanismo (1=contigua, 2=enlazada, 3=indexada): ", 1, 3);
    c->min_kb = leer_long("Tamano minimo de archivo (KB): ", 1, disco_kb);
    c->max_kb = leer_long("Tamano maximo de archivo (KB): ", c->min_kb, disco_kb);
    if (c->mec == ENLAZADA && c->bloque_kb * 1024 <= 4) {
        printf("Bloque demasiado pequeno para enlazada.\n");
        exit(1);
    }
}

/* ---------- Utilidades del disco ---------- */
static long contar_libres(const Config *c) {
    long n = 0;
    for (long i = 0; i < c->total_bloques; i++)
        if (disco[i] == LIBRE) n++;
    return n;
}

/* First-fit: primer hueco de n bloques consecutivos libres.
   Devuelve el bloque inicial o -1 si no existe. */
static long buscar_hueco(const Config *c, long n) {
    long corrida = 0;
    for (long i = 0; i < c->total_bloques; i++) {
        if (disco[i] == LIBRE) {
            corrida++;
            if (corrida == n) return i - n + 1;
        } else {
            corrida = 0;
        }
    }
    return -1;
}

/* Calcula huecos, hueco mas grande y fragmentacion externa (%) */
static double fragmentacion(const Config *c, long *n_huecos, long *mayor) {
    long libres = 0, corrida = 0;
    *n_huecos = 0;
    *mayor = 0;
    for (long i = 0; i < c->total_bloques; i++) {
        if (disco[i] == LIBRE) {
            libres++;
            if (corrida == 0) (*n_huecos)++;
            corrida++;
            if (corrida > *mayor) *mayor = corrida;
        } else {
            corrida = 0;
        }
    }
    if (libres == 0) return 0.0;
    return (1.0 - (double)*mayor / (double)libres) * 100.0;
}

static double utilizacion(const Config *c) {
    return 100.0 * (double)(c->total_bloques - contar_libres(c)) / (double)c->total_bloques;
}


/* Agrega un archivo a la tabla y devuelve su id */
static int registrar_archivo(long tam_kb, long n_datos, long *bloques) {
    if (n_archivos == cap_archivos) {
        cap_archivos = cap_archivos ? cap_archivos * 2 : 64;
        archivos = realloc(archivos, sizeof(Archivo) * (size_t)cap_archivos);
        if (!archivos) { perror("realloc"); exit(1); }
    }
    Archivo *a = &archivos[n_archivos];
    a->id = n_archivos;
    a->tam_kb = tam_kb;
    a->n_datos = n_datos;
    a->bloques = bloques;
    a->n_idx = 0;
    a->indices = NULL;
    a->activo = 1;
    creados++;
    return n_archivos++;
}

/* ---------- Asignacion contigua ---------- */
static int crear_contigua(const Config *c, long tam_kb, int *id_out) {
    long n = (tam_kb + c->bloque_kb - 1) / c->bloque_kb;   /* ceil */
    if (n > contar_libres(c)) return SIN_ESPACIO;

    long inicio = buscar_hueco(c, n);
    if (inicio < 0) return FRAGMENTADO;

    long *bl = malloc(sizeof(long) * (size_t)n);
    if (!bl) { perror("malloc"); exit(1); }
    int id = registrar_archivo(tam_kb, n, bl);
    for (long k = 0; k < n; k++) {
        bl[k] = inicio + k;
        disco[inicio + k] = id;
    }
    *id_out = id;
    return OK;
}

/* ---------- Asignacion enlazada ---------- */
/* Cada bloque guarda PUNTERO_BYTES de puntero, asi que el espacio util
   por bloque es (bloque - puntero). Los bloques pueden estar dispersos. */
static int crear_enlazada(const Config *c, long tam_kb, int *id_out) {
    long util  = c->bloque_kb * 1024 - PUNTERO_BYTES;
    long bytes = tam_kb * 1024;
    long n = (bytes + util - 1) / util;                    /* ceil */
    if (n > contar_libres(c)) return SIN_ESPACIO;

    long *bl = malloc(sizeof(long) * (size_t)n);
    if (!bl) { perror("malloc"); exit(1); }
    int id = registrar_archivo(tam_kb, n, bl);

    long k = 0;
    for (long i = 0; i < c->total_bloques && k < n; i++) {
        if (disco[i] == LIBRE) {          /* toma cualquier bloque libre */
            bl[k++] = i;
            disco[i] = id;
        }
    }
    *id_out = id;
    return OK;
}

/* ---------- Asignacion indexada ---------- */
/* Cada bloque indice guarda P punteros a datos y 1 puntero al siguiente
   indice (encadenados si el archivo es grande). */
static int crear_indexada(const Config *c, long tam_kb, int *id_out) {
    long ptrs_por_bloque = c->bloque_kb * 1024 / PUNTERO_BYTES;
    long P = ptrs_por_bloque - 1;                      /* datos por indice */
    long n_datos = (tam_kb + c->bloque_kb - 1) / c->bloque_kb;   /* ceil */
    long n_idx   = (n_datos + P - 1) / P;                        /* ceil */

    if (n_datos + n_idx > contar_libres(c)) return SIN_ESPACIO;

    long *bl = malloc(sizeof(long) * (size_t)n_datos);
    long *ix = malloc(sizeof(long) * (size_t)n_idx);
    if (!bl || !ix) { perror("malloc"); exit(1); }

    int id = registrar_archivo(tam_kb, n_datos, bl);
    archivos[id].n_idx = n_idx;
    archivos[id].indices = ix;

    long ki = 0, kd = 0;
    for (long i = 0; i < c->total_bloques && (ki < n_idx || kd < n_datos); i++) {
        if (disco[i] != LIBRE) continue;
        disco[i] = id;
        if (ki < n_idx) ix[ki++] = i;       /* primero se reservan los indices */
        else            bl[kd++] = i;
    }
    *id_out = id;
    return OK;
}

/* Despacha segun el mecanismo elegido */
static int crear_archivo(const Config *c, long tam_kb, int *id_out) {
    switch (c->mec) {
        case CONTIGUA: return crear_contigua(c, tam_kb, id_out);
         case INDEXADA: return crear_indexada(c, tam_kb, id_out);
          case ENLAZADA: return crear_enlazada(c, tam_kb, id_out);
        default:       return SIN_ESPACIO;
    }
}

/* Imprime la cadena de bloques de un archivo */
static void mostrar_cadena(int id) {
    Archivo *a = &archivos[id];
    if (a->n_idx > 0) {
        printf("   indice: ");
        for (long k = 0; k < a->n_idx; k++)
            printf("%ld%s", a->indices[k], k + 1 < a->n_idx ? ", " : "\n");
    }
    printf("   Datos: ");
    for (long k = 0; k < a->n_datos; k++)
        printf("%ld%s", a->bloques[k], k + 1 < a->n_datos ? " -> " : "\n");
}

/* Libera los bloques de un archivo (sirve para los 3 mecanismos) */
static void liberar_archivo(int id) {
    Archivo *a = &archivos[id];
    for (long k = 0; k < a->n_datos; k++) disco[a->bloques[k]] = LIBRE;
    for (long k = 0; k < a->n_idx; k++)   disco[a->indices[k]] = LIBRE;
    free(a->bloques);
    free(a->indices);
    a->bloques = NULL;
    a->indices = NULL;
    a->activo = 0;
    eliminados++;
}

/* Dibuja el disco: '.' libre, letra = archivo (id % 26) */
static void mostrar_disco(const Config *c) {
    for (long i = 0; i < c->total_bloques; i++) {
        putchar(disco[i] == LIBRE ? '.' : 'A' + (disco[i] % 26));
        if ((i + 1) % 64 == 0) putchar('\n');
    }
    putchar('\n');
}


/* ---------- Simulacion (Paso 5) ---------- */
static long tam_aleatorio(const Config *c) {
    return c->min_kb + rand() % (c->max_kb - c->min_kb + 1);
}

/* Devuelve el id de un archivo activo al azar, o -1 si no hay ninguno */
static int elegir_archivo_activo(void) {
    int activos = 0;
    for (int i = 0; i < n_archivos; i++)
        if (archivos[i].activo) activos++;
    if (activos == 0) return -1;

    int r = rand() % activos;
    for (int i = 0; i < n_archivos; i++)
        if (archivos[i].activo && r-- == 0) return i;
    return -1;
}

/* ---------- Acceso logico (Paso 6) ---------- */
static void acceder(const Config *c, int id) {
    Archivo *a = &archivos[id];
    long bytes = a->tam_kb * 1024;
    long pos = (long)(((unsigned long)rand() * 32768UL + (unsigned long)rand()) % (unsigned long)bytes);
    long bb = c->bloque_kb * 1024;
    long k, accesos;

    if (c->mec == ENLAZADA) {
        k = pos / (bb - PUNTERO_BYTES);
        accesos = k + 1;
    } else if (c->mec == INDEXADA) {
        long P = bb / PUNTERO_BYTES - 1;
        k = pos / bb;
        accesos = (k / P) + 1 + 1;
    } else {
        k = pos / bb;
        accesos = 1;
    }
    if (k >= a->n_datos) k = a->n_datos - 1;   /* proteccion */

    printf("[ACCESO] archivo %d: posicion logica %ld (byte) -> bloque logico %ld "
           "-> bloque fisico %ld | accesos: %ld\n",
           id, pos, k, a->bloques[k], accesos);

    total_accesos += accesos;
    n_consultas++;
}

int main(int argc, char **argv) {
    srand(argc > 1 ? (unsigned)atoi(argv[1]) : (unsigned)time(NULL));

    Config cfg;
    leer_config(&cfg);

    disco = malloc(sizeof(int) * (size_t)cfg.total_bloques);
    if (!disco) { perror("malloc"); return 1; }
    for (long i = 0; i < cfg.total_bloques; i++) disco[i] = LIBRE;

    const char *nombres[] = {"", "contigua", "enlazada", "indexada"};
    printf("\nDisco: %ld MB | bloque: %ld KB | bloques: %ld | mecanismo: %s\n",
           cfg.disco_mb, cfg.bloque_kb, cfg.total_bloques, nombres[cfg.mec]);
    printf("Archivos entre %ld y %ld KB\n", cfg.min_kb, cfg.max_kb);
    printf("\nIniciando simulacion (Ctrl+C para abortar)...\n\n");

    int t = 0, terminar = 0;
    const char *motivo = "";    
while (!terminar) {
        sleep(1);
        t++;

        /* Cada 2 s: crear un archivo */
        if (t % 2 == 0) {
            long tam = tam_aleatorio(&cfg);
            int id;
            int r = crear_archivo(&cfg, tam, &id);
            if (r == OK) {
                printf("[t=%3ds] CREA archivo %d (%ld KB) -> %ld bloques de datos\n",
                       t, id, tam, archivos[id].n_datos);
                mostrar_cadena(id);
            } else {
                printf("[t=%3ds] NO SE PUDO CREAR archivo de %ld KB: %s\n", t, tam,
                       r == SIN_ESPACIO ? "no hay espacio suficiente"
                                        : "fragmentacion externa");

                motivo = (r == SIN_ESPACIO) ? "no hay espacio suficiente"
                                            : "fragmentacion externa (hay espacio pero no contiguo)";
                terminar = 1;
            }
        }

        /* Desde t=30, cada 5 s: eliminar un archivo al azar */
                if (!terminar && t >= 30 && t % 5 == 0) {
            int ida = elegir_archivo_activo();
            if (ida >= 0) acceder(&cfg, ida);

            int id = elegir_archivo_activo();
            if (id >= 0) {
                printf("[t=%3ds] ELIMINA archivo %d (%ld KB)\n", t, id, archivos[id].tam_kb);
                liberar_archivo(id);
            }            {
                long nh, may;
                double f = fragmentacion(&cfg, &nh, &may);
                printf("[FRAG] huecos: %ld | hueco mayor: %ld bloques | "
                       "fragmentacion externa: %.2f%% | uso: %.2f%%\n",
                       nh, may, f, utilizacion(&cfg));
            }
            if (cfg.total_bloques <= 512) mostrar_disco(&cfg);
        }
    }

        long nh, may;
    double f = fragmentacion(&cfg, &nh, &may);
    printf("\n========== ESTADISTICAS FINALES ==========\n");
    printf("Mecanismo: %s\n", nombres[cfg.mec]);
    printf("Tiempo de simulacion: %d s\n", t);
    printf("Motivo de termino: %s\n", motivo);
    printf("Archivos creados: %d | eliminados: %d | activos: %d\n",
           creados, eliminados, creados - eliminados);
    printf("Utilizacion del disco: %.2f%% (%ld de %ld bloques libres)\n",
           utilizacion(&cfg), contar_libres(&cfg), cfg.total_bloques);
    printf("Fragmentacion externa: %.2f%% (%ld huecos, mayor de %ld bloques)\n", f, nh, may);
    if (n_consultas > 0)
        printf("Promedio de accesos por consulta: %.2f (%ld consultas)\n",
               (double)total_accesos / (double)n_consultas, n_consultas);
    else
        printf("Promedio de accesos: sin consultas (la simulacion termino antes de t=30)\n");
    printf("=================================\n");


    for (int i = 0; i < n_archivos; i++)
        if (archivos[i].activo) { free(archivos[i].bloques); free(archivos[i].indices); }
    free(archivos);
    free(disco);
    return 0;
}
