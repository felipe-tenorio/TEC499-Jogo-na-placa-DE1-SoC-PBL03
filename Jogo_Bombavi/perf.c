//medição de desempenho
#define _POSIX_C_SOURCE 200809L
#include "perf.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define AWAIT_MAX 16 //teclas processadas esperando aparecer na tela

typedef struct { //estatística simples, n, soma, mín, máx
    uint32_t n, over; //quantidade de amostras e quantas passaram do limite
    double sum, min, max, last; //soma, mínimo, máximo e última amostra
} Stat;

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER; //protege todas as medições

//latência
static uint64_t pend_t0; //1ª tecla ainda não processada (0 = nenhuma)
static struct { uint64_t t0; uint32_t tick; } await_q[AWAIT_MAX]; //teclas esperando o vga
static int await_n; //quantas na fila
static Stat lat_logic_w, lat_screen_w; //janela de 1 s
static Stat lat_logic_t, lat_screen_t; //total da execução

//lógica
static uint32_t tick_id; //quadros concluídos
static uint64_t tick_t0, tick_prev; //início do quadro atual e do anterior
static Stat tick_iv_w, tick_work_w, tick_iv_t; //intervalo entre quadros e tempo de trabalho
static uint32_t ticks_w; //quadros de lógica na janela

//vídeo
static uint32_t frames_w; //quadros mostrados na janela

//processador (uso total da placa, lido de /proc/stat)
static uint64_t cpu_busy0, cpu_total0; //contadores no início da janela
static Stat cpu_t; //uso em % de cada janela, total da execução

//janela de relatório
static uint64_t win_t0; //início da janela
static int ups_val, fps_val; //últimos valores medidos
static double ups_min_t = 1e9; //pior ups de uma janela (depois do início)
static int windows; //janelas medidas

//adiciona uma amostra à estatística (limit > 0 conta as que passaram)
static void st_add(Stat *s, double v, double limit)
{
    if (s->n == 0 || v < s->min) s->min = v;
    if (s->n == 0 || v > s->max) s->max = v;
    s->n++;
    s->sum += v;
    s->last = v;
    if (limit > 0 && v > limit) s->over++;
}

static double st_avg(const Stat *s) { return s->n ? s->sum / s->n : 0.0; } //média

uint64_t perf_now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

//lê os contadores do processador (todos os núcleos somados), 0 = falhou
static int cpu_read(uint64_t *busy, uint64_t *total)
{
    unsigned long long v[8] = {0}; //user nice system idle iowait irq softirq steal
    FILE *f = fopen("/proc/stat", "r");
    if (!f) return 0;
    int n = fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
                   &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
    fclose(f);
    if (n < 4) return 0; //kernels antigos têm menos campos, o resto fica zerado
    uint64_t all = 0;
    for (int i = 0; i < 8; i++) all += v[i];
    *total = all;
    *busy = all - v[3] - v[4]; //ocupado = tudo menos idle e iowait
    return 1;
}

void perf_init(void)
{
    pthread_mutex_lock(&mtx);
    pend_t0 = 0;
    await_n = 0;
    memset(&lat_logic_w, 0, sizeof lat_logic_w); memset(&lat_screen_w, 0, sizeof lat_screen_w);
    memset(&lat_logic_t, 0, sizeof lat_logic_t); memset(&lat_screen_t, 0, sizeof lat_screen_t);
    memset(&tick_iv_w, 0, sizeof tick_iv_w); memset(&tick_work_w, 0, sizeof tick_work_w);
    memset(&tick_iv_t, 0, sizeof tick_iv_t);
    memset(&cpu_t, 0, sizeof cpu_t);
    if (!cpu_read(&cpu_busy0, &cpu_total0)) cpu_busy0 = cpu_total0 = 0;
    tick_id = 0; tick_prev = 0; ticks_w = frames_w = 0;
    win_t0 = perf_now_ns();
    ups_val = fps_val = 0;
    ups_min_t = 1e9; windows = 0;
    pthread_mutex_unlock(&mtx);
}

//entrada
void perf_key_event(uint64_t t_ns)
{
    uint64_t now = perf_now_ns();
    if (t_ns == 0 || t_ns > now) t_ns = now; //sem carimbo válido: usa agora
    pthread_mutex_lock(&mtx);
    if (pend_t0 == 0) pend_t0 = t_ns; //mede a mais antiga ainda pendente
    pthread_mutex_unlock(&mtx);
}

void perf_key_consumed(void)
{
    uint64_t now = perf_now_ns();
    pthread_mutex_lock(&mtx);
    if (pend_t0) {
        double ms = (now - pend_t0) / 1e6; //entrada -> lógica em ms
        st_add(&lat_logic_w, ms, PERF_REQ_LAT_MS);
        st_add(&lat_logic_t, ms, PERF_REQ_LAT_MS);
        if (await_n < AWAIT_MAX) { //espera o quadro aparecer na tela
            await_q[await_n].t0 = pend_t0;
            await_q[await_n].tick = tick_id; //processada no quadro tick_id (ainda não concluído)
            await_n++;
        }
        pend_t0 = 0;
    }
    pthread_mutex_unlock(&mtx);
}

//lógica
void perf_tick_begin(void)
{
    uint64_t now = perf_now_ns();
    pthread_mutex_lock(&mtx);
    if (tick_prev) { //intervalo desde o quadro anterior
        double iv = (now - tick_prev) / 1e6;
        st_add(&tick_iv_w, iv, 1000.0 / PERF_REQ_UPS + 1.0);
        st_add(&tick_iv_t, iv, 1000.0 / PERF_REQ_UPS + 1.0);
    }
    tick_prev = now;
    tick_t0 = now;
    pthread_mutex_unlock(&mtx);
}

void perf_tick_end(void)
{
    uint64_t now = perf_now_ns();
    pthread_mutex_lock(&mtx);
    st_add(&tick_work_w, (now - tick_t0) / 1e6, 0); //tempo gasto na lógica
    tick_id++;
    ticks_w++;
    pthread_mutex_unlock(&mtx);
}

uint32_t perf_tick_id(void)
{
    pthread_mutex_lock(&mtx);
    uint32_t id = tick_id;
    pthread_mutex_unlock(&mtx);
    return id;
}

//vídeo
void perf_frame_shown(uint32_t drawn_tick_id)
{
    uint64_t now = perf_now_ns();
    pthread_mutex_lock(&mtx);
    frames_w++;
    int k = 0; //teclas que continuam esperando
    for (int i = 0; i < await_n; i++) {
        if (drawn_tick_id > await_q[i].tick) { //o quadro mostrado já tem a reação
            double ms = (now - await_q[i].t0) / 1e6;
            st_add(&lat_screen_w, ms, PERF_REQ_LAT_MS);
            st_add(&lat_screen_t, ms, PERF_REQ_LAT_MS);
        } else {
            await_q[k++] = await_q[i];
        }
    }
    await_n = k;
    pthread_mutex_unlock(&mtx);
}

int perf_ups(void) { pthread_mutex_lock(&mtx); int v = ups_val; pthread_mutex_unlock(&mtx); return v; }
int perf_fps(void) { pthread_mutex_lock(&mtx); int v = fps_val; pthread_mutex_unlock(&mtx); return v; }

//relatório
void perf_report(void)
{
    uint64_t now = perf_now_ns();
    char lat[160] = "";
    char cpu[32] = "";
    uint64_t busy, total;

    pthread_mutex_lock(&mtx);
    double secs = (now - win_t0) / 1e9;
    if (secs < 1.0) { pthread_mutex_unlock(&mtx); return; } //ainda não passou 1 s

    //ups pelo intervalo médio entre quadros (não oscila com o encaixe da janela)
    double ups = tick_iv_w.n ? 1000.0 / st_avg(&tick_iv_w) : ticks_w / secs;
    double fps = frames_w / secs;
    ups_val = (int)(ups + 0.5); //arredonda
    fps_val = (int)(fps + 0.5);
    if (++windows > 1 && ups < ups_min_t) ups_min_t = ups; //ignora a 1ª janela (partida)

    if (cpu_read(&busy, &total)) { //uso do processador na janela
        if (total > cpu_total0) {
            double pct = 100.0 * (double)(busy - cpu_busy0) / (double)(total - cpu_total0);
            st_add(&cpu_t, pct, 0);
            snprintf(cpu, sizeof cpu, " | cpu %.1f%%", pct);
        }
        cpu_busy0 = busy;
        cpu_total0 = total;
    }

    if (lat_screen_w.n || lat_logic_w.n)
        snprintf(lat, sizeof lat,
                 " | latencia entrada->logica med %.1f max %.1f ms, entrada->tela med %.1f max %.1f ms (%u teclas%s)",
                 st_avg(&lat_logic_w), lat_logic_w.max, st_avg(&lat_screen_w), lat_screen_w.max,
                 lat_logic_w.n, lat_screen_w.over ? ", ACIMA DE 100 ms!" : "");

    printf("[perf] logica %.1f Hz (intervalo max %.1f ms, trabalho med %.2f ms) | video %.1f fps%s%s\n",
           ups, tick_iv_w.max, st_avg(&tick_work_w), fps, cpu, lat);
    fflush(stdout);

    //começa uma janela nova
    memset(&lat_logic_w, 0, sizeof lat_logic_w);
    memset(&lat_screen_w, 0, sizeof lat_screen_w);
    memset(&tick_iv_w, 0, sizeof tick_iv_w);
    memset(&tick_work_w, 0, sizeof tick_work_w);
    ticks_w = frames_w = 0;
    win_t0 = now;
    pthread_mutex_unlock(&mtx);
}

int perf_summary(void)
{
    pthread_mutex_lock(&mtx);
    int ok_ups = windows <= 1 || ups_min_t >= PERF_REQ_UPS - 0.5; //pior janela atingiu 30
    int ok_lat = lat_screen_t.n == 0 || lat_screen_t.max <= PERF_REQ_LAT_MS; //nenhuma tecla passou de 100 ms

    printf("\n================ DESEMPENHO (execucao inteira) ================\n");
    if (windows > 1)
        printf(" Logica : pior janela de 1 s = %.1f Hz | intervalo med %.2f ms, max %.2f ms\n",
               ups_min_t, st_avg(&tick_iv_t), tick_iv_t.max);
    if (cpu_t.n)
        printf(" CPU    : med %.1f%%  min %.1f%%  max %.1f%% (janelas de 1 s)\n",
               st_avg(&cpu_t), cpu_t.min, cpu_t.max);
    printf(" Teclas : %u medidas\n", lat_logic_t.n);
    if (lat_logic_t.n)
        printf("   entrada -> logica : min %.1f  med %.1f  max %.1f ms\n",
               lat_logic_t.min, st_avg(&lat_logic_t), lat_logic_t.max);
    if (lat_screen_t.n)
        printf("   entrada -> tela   : min %.1f  med %.1f  max %.1f ms  (%u acima de %d ms)\n",
               lat_screen_t.min, st_avg(&lat_screen_t), lat_screen_t.max, lat_screen_t.over, PERF_REQ_LAT_MS);
    printf(" Requisito >= %d atualizacoes/s : %s\n", PERF_REQ_UPS, ok_ups ? "OK" : "FALHOU");
    printf(" Requisito resposta <= %d ms    : %s\n", PERF_REQ_LAT_MS,
           lat_screen_t.n ? (ok_lat ? "OK" : "FALHOU") : "(nenhuma tecla medida)");
    printf("===============================================================\n");
    pthread_mutex_unlock(&mtx);
    return ok_ups && ok_lat ? 0 : 1;
}