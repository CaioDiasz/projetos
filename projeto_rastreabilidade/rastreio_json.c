#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include <windows.h>  
#include <direct.h>   

#define MAX_EVENTS 100
#define BUF_READ_CHUNK 4096

typedef struct {
    char device_id[100];
    char etapa[100];
    char local[150];
    char serial[100];
    char data_hora[64];
    unsigned long hash_anterior;
    unsigned long hash_atual;
} Block;

Block blockchain[MAX_EVENTS];
int count = 0;



static char *read_file_all(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc(sz + 1);
    if (!buf) { fclose(f); return NULL; }
    fread(buf, 1, sz, f);
    buf[sz] = '\0';
    fclose(f);
    return buf;
}


int json_extract_string(const char *buf, const char *field, char *out, size_t out_sz) {
    char pattern[128];
    snprintf(pattern, sizeof(pattern), "\"%s\"", field);
    char *p = strstr(buf, pattern);
    if (!p) return 0;
    
    char *colon = strchr(p, ':');
    if (!colon) return 0;
    
    char *q = strchr(colon, '\"');
    if (!q) return 0;
    q++; 
    char *end = strchr(q, '\"');
    if (!end) return 0;
    size_t len = (size_t)(end - q);
    if (len >= out_sz) len = out_sz - 1;
    strncpy(out, q, len);
    out[len] = '\0';
    return 1;
}


int json_extract_ulong(const char *buf, const char *field, unsigned long *out) {
    char pattern[128];
    snprintf(pattern, sizeof(pattern), "\"%s\"", field);
    char *p = strstr(buf, pattern);
    if (!p) return 0;
    char *colon = strchr(p, ':');
    if (!colon) return 0;
    char *q = colon + 1;
    
    while (*q == ' ' || *q == '\t') q++;
    
    unsigned long val = 0;
    int read = 0;
    if (sscanf(q, "%lu", &val) == 1) read = 1;
    if (!read) return 0;
    *out = val;
    return 1;
}


unsigned long gerar_hash(const char *dados, unsigned long anterior) {
    unsigned long hash = anterior ? anterior : 5381UL;
    while (*dados) {
        hash = ((hash << 5) + hash) + (unsigned char)(*dados++);
        hash %= 1000000007UL;
    }
    return hash;
}


void salvar_json() {
    FILE *f = fopen("data.json", "w");
    if (!f) {
        printf("Erro: não foi possível abrir data.json para escrita.\n");
        return;
    }
    fprintf(f, "[\n");
    for (int i = 0; i < count; ++i) {
        
        fprintf(f, "  {\"device_id\":\"%s\", \"etapa\":\"%s\", \"local\":\"%s\", \"serial\":\"%s\", \"data_hora\":\"%s\", \"hash_anterior\":%lu, \"hash_atual\":%lu}%s\n",
                blockchain[i].device_id,
                blockchain[i].etapa,
                blockchain[i].local,
                blockchain[i].serial,
                blockchain[i].data_hora,
                blockchain[i].hash_anterior,
                blockchain[i].hash_atual,
                (i < count-1) ? "," : "");
    }
    fprintf(f, "]\n");
    fclose(f);
}


void carregar_json() {
    char *buf = read_file_all("data.json");
    if (!buf) return;
    count = 0;

    
    char *p = buf;
    while ( (p = strstr(p, "\"device_id\"")) != NULL ) {
        if (count >= MAX_EVENTS) break;
       
        char *obj_start = p;
        
        char *brace = obj_start;
        while (brace > buf && *brace != '{') --brace;
        if (*brace == '{') obj_start = brace;
        
        char *obj_end = strchr(obj_start, '}');
        if (!obj_end) break;
        size_t obj_len = (size_t)(obj_end - obj_start + 1);
        
        char *objbuf = malloc(obj_len + 1);
        if (!objbuf) break;
        memcpy(objbuf, obj_start, obj_len);
        objbuf[obj_len] = '\0';

        
        Block b;
        memset(&b, 0, sizeof(b));
        unsigned long ha=0, h=0;
        int ok = 0;
        if (json_extract_string(objbuf, "device_id", b.device_id, sizeof(b.device_id)) &&
            json_extract_string(objbuf, "etapa", b.etapa, sizeof(b.etapa)) &&
            json_extract_string(objbuf, "local", b.local, sizeof(b.local)) &&
            json_extract_string(objbuf, "serial", b.serial, sizeof(b.serial)) &&
            json_extract_string(objbuf, "data_hora", b.data_hora, sizeof(b.data_hora)) &&
            json_extract_ulong(objbuf, "hash_anterior", &ha) &&
            json_extract_ulong(objbuf, "hash_atual", &h)) {
            b.hash_anterior = ha;
            b.hash_atual = h;
          
            blockchain[count++] = b;
            ok = 1;
        }
        free(objbuf);
        if (!ok) {
            
        }
        p = obj_end + 1;
    }

    free(buf);
}



void listar_por_serial() {
    char busca[128];
    printf("\nDigite o SERIAL do dispositivo (ex: A20-SAM-9982): ");
    scanf(" %[^\n]", busca);

    int encontrou = 0;
    printf("\n====================================================\n");
    printf("        HISTÓRICO COMPLETO DO SERIAL: %s\n", busca);
    printf("====================================================\n\n");
    for (int i = 0; i < count; ++i) {
        if (strcmp(blockchain[i].serial, busca) == 0) {
            encontrou = 1;
            printf("• %s\n", blockchain[i].data_hora);
            printf("  Dispositivo: %s\n", blockchain[i].device_id);
            printf("  Etapa:       %s\n", blockchain[i].etapa);
            printf("  Local:       %s\n", blockchain[i].local);
            printf("  Hash atual:  %lu\n", blockchain[i].hash_atual);
            printf("----------------------------------------------------\n");
        }
    }
    if (!encontrou) {
        printf("⚠ Nenhum histórico encontrado para o serial informado.\n");
    }
}

void registrar_evento() {
    if (count >= MAX_EVENTS) { printf("Limite de eventos atingido.\n"); return; }
    Block novo;
    char concat[512];
    memset(&novo, 0, sizeof(novo));

    printf("\nID do dispositivo (ex: Notebook Dell): ");
    scanf(" %[^\n]", novo.device_id);

    printf("Etapa (coleta, triagem, desmontagem...): ");
    scanf(" %[^\n]", novo.etapa);

    printf("Local da etapa: ");
    scanf(" %[^\n]", novo.local);

    printf("Serial do dispositivo (único): ");
    scanf(" %[^\n]", novo.serial);

    time_t agora = time(NULL);
    strftime(novo.data_hora, sizeof(novo.data_hora), "%d/%m/%Y %H:%M:%S", localtime(&agora));

    unsigned long anterior = (count == 0 ? 0 : blockchain[count-1].hash_atual);
    snprintf(concat, sizeof(concat), "%s|%s|%s|%s|%s", novo.device_id, novo.etapa, novo.local, novo.serial, novo.data_hora);

    novo.hash_anterior = anterior;
    novo.hash_atual = gerar_hash(concat, anterior);

    blockchain[count++] = novo;
    salvar_json();
    printf("\n✅ Evento registrado e salvo com sucesso!\n");
}

void menu_loop() {
    int opt;
    do {
        printf("\n==============================================\n");
        printf("      SISTEMA DE RASTREABILIDADE ELETRÔNICA\n");
        printf("==============================================\n");
        printf("1 - Registrar novo evento\n");
        printf("2 - Consultar histórico por SERIAL\n");
        printf("3 - Sair\n");
        printf("----------------------------------------------\n");
        printf("Escolha: ");
        if (scanf("%d", &opt) != 1) { while(getchar()!='\n'); opt = 0; }
        switch (opt) {
            case 1: registrar_evento(); break;
            case 2: listar_por_serial(); break;
            case 3: printf("Saindo...\n"); break;
            default: printf("Opção inválida.\n");
        }
    } while (opt != 3);
}

int main() {
    system("chcp 65001 > nul"); 


    char caminho[260];
    GetModuleFileName(NULL, caminho, sizeof(caminho));
    for (int i = (int)strlen(caminho) - 1; i >= 0; --i) {
        if (caminho[i] == '\\') { caminho[i+1] = '\0'; break; }
    }
    chdir(caminho);

    
    FILE *f = fopen("data.json", "r");
    if (!f) {
        FILE *g = fopen("data.json", "w");
        if (g) {
            fprintf(g, "[]\n");
            fclose(g);
        }
    } else fclose(f);

    carregar_json();
    menu_loop();
    return 0;
}
