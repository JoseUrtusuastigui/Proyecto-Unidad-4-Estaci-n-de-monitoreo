#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>

/* Rutinas implementadas en ensamblador (cdecl) */
extern void limpiar_pantalla(void);
extern void mostrar_estado(int estado, const char *texto);
extern unsigned int unidades_nuevas(unsigned int actuales, unsigned int previas);
extern int  unidad_presente(unsigned int mascara, int indice);
extern int  siguiente_unidad(unsigned int mascara, int desde);
extern void ruta_unidad(char *destino, int indice, const char *nombre);
extern int  perfil_leer(const char *texto, char *sitio, int *intervalo);
extern int  csv_inicio(const char *texto);
extern int  csv_siguiente(const char *texto, int pos, char *temp);
extern int  encabezado_resultados(char *destino);
extern void formato_detectada(char *destino, const char *sitio);
extern void formato_lectura(char *destino, int numero, const char *temp);
extern int  formato_fila(char *destino, const char *sitio, int numero, const char *temp);

enum { ESPERA, DETECTADA, LEYENDO, LECTURA, TERMINADO, ERROR_ABRIR, ERROR_ESCRIBIR };

static char ini[1024], csv[16384], res[16384];
static char ruta[64], sitio[64], temp[32], msg[128];

/* Lee un archivo completo; regresa los bytes leidos o -1 si falla */
static int leer_archivo(const char *nombre, char *buffer, int max)
{
    FILE *f = fopen(nombre, "rb");
    int n;
    if (!f) return -1;
    n = (int)fread(buffer, 1, max - 1, f);
    if (ferror(f)) n = -1; else buffer[n] = 0;
    fclose(f);
    return n;
}

/* Una conexion valida = una sesion. Regresa 1 si la unidad tenia perfil */
static int sesion(int unidad)
{
    int intervalo, pos, lon, num = 0, ok;
    FILE *f;

    ruta_unidad(ruta, unidad, "sensor.ini");
    if (leer_archivo(ruta, ini, sizeof ini) < 0 || !perfil_leer(ini, sitio, &intervalo))
        return 0;

    formato_detectada(msg, sitio);
    mostrar_estado(DETECTADA, msg);
    Sleep(1500);
    mostrar_estado(LEYENDO, NULL);
    Sleep(1500);

    ruta_unidad(ruta, unidad, "lecturas.csv");
    if (leer_archivo(ruta, csv, sizeof csv) < 0) {
        mostrar_estado(ERROR_ABRIR, NULL);
        return 1;
    }

    lon = encabezado_resultados(res);
    pos = csv_inicio(csv);
    while (lon < (int)sizeof res - 100 && (pos = csv_siguiente(csv, pos, temp)) >= 0) {
        formato_lectura(msg, ++num, temp);
        mostrar_estado(LECTURA, msg);
        lon += formato_fila(res + lon, sitio, num, temp);
        Sleep(intervalo);
    }

    ruta_unidad(ruta, unidad, "resultados.csv");
    f  = fopen(ruta, "wb");
    ok = f && fwrite(res, 1, lon, f) == (size_t)lon;
    if (f && fclose(f) != 0) ok = 0;
    mostrar_estado(ok ? TERMINADO : ERROR_ESCRIBIR, NULL);
    return 1;
}

int main(void)
{
    unsigned int previas = 0, actuales, nuevas;
    int conectada = 0, unidad = 0, u;

    limpiar_pantalla();
    mostrar_estado(ESPERA, NULL);

    for (;;) {
        actuales = GetLogicalDrives();
        if (conectada) {
            if (!unidad_presente(actuales, unidad)) {
                conectada = 0;
                previas = actuales;
                mostrar_estado(ESPERA, NULL);
            }
        } else {
            nuevas  = unidades_nuevas(actuales, previas);
            previas = actuales;
            for (u = siguiente_unidad(nuevas, 0); u >= 0 && !conectada;
                 u = siguiente_unidad(nuevas, u + 1))
                if (sesion(u)) { conectada = 1; unidad = u; }
        }
        Sleep(300);
    }
}
