#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef RESERVA_HTTP
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif

#define CAPACIDADE 10
#define ASSENTO_LIVRE 0
#define ASSENTO_OCUPADO 1

#define SETOR_FUMANTE_INICIO 0
#define SETOR_FUMANTE_FIM 4
#define SETOR_NAO_FUMANTE_INICIO 5
#define SETOR_NAO_FUMANTE_FIM 9

#define OPCAO_FUMANTE 1
#define OPCAO_NAO_FUMANTE 2
#define OPCAO_ENCERRAR 0

#define LEITURA_OK 1
#define LEITURA_INVALIDA 0
#define LEITURA_EOF -1

#define TENTATIVAS_RESERVA_MAX 3

#define RESERVA_OK 0
#define RESERVA_SETOR_LOTADO 1
#define RESERVA_PROXIMO_VOO 2
#define RESERVA_ERRO 3
#define RESERVA_AVIAO_LOTADO 4
#define RESERVA_ASSENTO_OCUPADO 5
#define RESERVA_ASSENTO_INVALIDO 6

typedef struct {
    int codigo;
    int assento;
    int setor_fumante;
    int setor_alternativo_fumante;
    int setor_alternativo_disponivel;
    const char *mensagem;
} ResultadoReserva;

/* ===================== Sistema completo de voos ===================== */

#define MAX_VOOS 4
#define MAX_RESERVAS 200

#define TAM_NOME 100
#define TAM_CPF 15
#define TAM_GENERO 25
#define TAM_TELEFONE 20
#define TAM_DESTINO 40
#define TAM_DATA 11
#define TAM_HORA 6

typedef struct {
    int id;
    char destino[TAM_DESTINO];
    char dia[TAM_DATA];
    char horario[TAM_HORA];
    int assentos[CAPACIDADE];
} Voo;

typedef struct {
    char nomeCompleto[TAM_NOME];
    char cpf[TAM_CPF];
    char genero[TAM_GENERO];
    char telefone[TAM_TELEFONE];
} Passageiro;

typedef struct {
    int idVoo;
    int numeroAssento;
    Passageiro passageiro;
} Reserva;

static Voo voos[MAX_VOOS] = {
    {1, "Salvador (SSA)",         "28/06/2026", "08:15", {0}},
    {2, "Sao Paulo (GRU)",        "28/06/2026", "14:40", {0}},
    {3, "Rio de Janeiro (GIG)",   "29/06/2026", "09:30", {0}},
    {4, "Recife (REC)",           "29/06/2026", "19:05", {0}}
};

static Reserva bancoReservas[MAX_RESERVAS];
static int totalReservas = 0;

static void limparBufferEntrada(void)
{
    int caractere;

    while ((caractere = getchar()) != '\n' && caractere != EOF) {
        /* descarta caracteres restantes da linha */
    }
}

static int lerInteiro(const char *mensagem, int minimo, int maximo, int *valorLido)
{
    int valor;
    int resultadoLeitura;

    if (valorLido == NULL) {
        return LEITURA_INVALIDA;
    }

    while (1) {
        if (mensagem != NULL && mensagem[0] != '\0') {
            printf("%s", mensagem);
        }

        resultadoLeitura = scanf("%d", &valor);

        if (resultadoLeitura == EOF) {
            limparBufferEntrada();
            return LEITURA_EOF;
        }

        if (resultadoLeitura != 1) {
            printf("Entrada invalida. Digite um numero entre %d e %d.\n", minimo, maximo);
            limparBufferEntrada();
            continue;
        }

        limparBufferEntrada();

        if (valor < minimo || valor > maximo) {
            printf("Entrada invalida. Digite um numero entre %d e %d.\n", minimo, maximo);
            continue;
        }

        *valorLido = valor;
        return LEITURA_OK;
    }
}

static int lerSimNao(const char *mensagem, int *respostaSim)
{
    char resposta[32];

    if (respostaSim == NULL) {
        return LEITURA_INVALIDA;
    }

    while (1) {
        printf("%s", mensagem);

        if (scanf("%31s", resposta) == EOF) {
            limparBufferEntrada();
            return LEITURA_EOF;
        }

        limparBufferEntrada();

        if (strcmp(resposta, "s") == 0 || strcmp(resposta, "S") == 0 ||
            strcmp(resposta, "sim") == 0 || strcmp(resposta, "SIM") == 0 ||
            strcmp(resposta, "Sim") == 0) {
            *respostaSim = 1;
            return LEITURA_OK;
        }

        if (strcmp(resposta, "n") == 0 || strcmp(resposta, "N") == 0 ||
            strcmp(resposta, "nao") == 0 || strcmp(resposta, "NAO") == 0 ||
            strcmp(resposta, "não") == 0 || strcmp(resposta, "NÃO") == 0 ||
            strcmp(resposta, "Nao") == 0 || strcmp(resposta, "Não") == 0) {
            *respostaSim = 0;
            return LEITURA_OK;
        }

        printf("Entrada invalida. Digite 's' para sim ou 'n' para nao.\n");
    }
}

static int indiceAssentoValido(int indice)
{
    return indice >= 0 && indice < CAPACIDADE;
}

static int numeroAssentoValido(int numeroAssento)
{
    return numeroAssento >= 1 && numeroAssento <= CAPACIDADE;
}

static int intervaloSetorValido(int inicio, int fim)
{
    if (!indiceAssentoValido(inicio) || !indiceAssentoValido(fim)) {
        return 0;
    }

    return inicio <= fim;
}

static int assentoEstaLivre(const int assentos[CAPACIDADE], int indice)
{
    if (!indiceAssentoValido(indice)) {
        return 0;
    }

    return assentos[indice] == ASSENTO_LIVRE;
}

static int assentoEstaOcupado(const int assentos[CAPACIDADE], int indice)
{
    if (!indiceAssentoValido(indice)) {
        return 1;
    }

    return assentos[indice] == ASSENTO_OCUPADO;
}

static int assentoPertenceAoSetorFumante(int indice)
{
    return indice >= SETOR_FUMANTE_INICIO && indice <= SETOR_FUMANTE_FIM;
}

static int assentoPertenceAoSetorNaoFumante(int indice)
{
    return indice >= SETOR_NAO_FUMANTE_INICIO && indice <= SETOR_NAO_FUMANTE_FIM;
}

static void normalizarEstadoAssentos(int assentos[CAPACIDADE])
{
    int indice;

    for (indice = 0; indice < CAPACIDADE; indice++) {
        if (assentos[indice] != ASSENTO_LIVRE) {
            assentos[indice] = ASSENTO_OCUPADO;
        }
    }
}

static void inicializarAssentos(int assentos[CAPACIDADE])
{
    int indice;

    for (indice = 0; indice < CAPACIDADE; indice++) {
        assentos[indice] = ASSENTO_LIVRE;
    }
}

static int setorLotado(const int assentos[CAPACIDADE], int inicio, int fim)
{
    int indice;

    if (!intervaloSetorValido(inicio, fim)) {
        return 1;
    }

    for (indice = inicio; indice <= fim; indice++) {
        if (assentoEstaLivre(assentos, indice)) {
            return 0;
        }
    }

    return 1;
}

static int aviaoLotado(const int assentos[CAPACIDADE])
{
    return setorLotado(assentos, SETOR_FUMANTE_INICIO, SETOR_FUMANTE_FIM) &&
           setorLotado(assentos, SETOR_NAO_FUMANTE_INICIO, SETOR_NAO_FUMANTE_FIM);
}

static int encontrarAssentoLivre(const int assentos[CAPACIDADE], int inicio, int fim)
{
    int indice;

    if (!intervaloSetorValido(inicio, fim)) {
        return -1;
    }

    for (indice = inicio; indice <= fim; indice++) {
        if (assentoEstaLivre(assentos, indice)) {
            return indice;
        }
    }

    return -1;
}

static int reservarAssento(int assentos[CAPACIDADE], int indice)
{
    if (!indiceAssentoValido(indice)) {
        return 0;
    }

    if (!assentoEstaLivre(assentos, indice)) {
        return 0;
    }

    assentos[indice] = ASSENTO_OCUPADO;

    if (!assentoEstaOcupado(assentos, indice)) {
        assentos[indice] = ASSENTO_LIVRE;
        return 0;
    }

    return 1;
}

static int tentarReservarNoSetor(int assentos[CAPACIDADE], int inicio, int fim, int *indiceReservado)
{
    int tentativa;
    int indiceAssento;

    if (indiceReservado == NULL) {
        return 0;
    }

    *indiceReservado = -1;

    for (tentativa = 0; tentativa < TENTATIVAS_RESERVA_MAX; tentativa++) {
        normalizarEstadoAssentos(assentos);

        indiceAssento = encontrarAssentoLivre(assentos, inicio, fim);
        if (indiceAssento == -1) {
            return 0;
        }

        if (reservarAssento(assentos, indiceAssento)) {
            *indiceReservado = indiceAssento;
            return 1;
        }
    }

    return 0;
}

static void imprimirCartaoEmbarque(int numeroAssento, int setorFumante)
{
    if (!numeroAssentoValido(numeroAssento)) {
        printf("Erro interno: numero de assento invalido.\n\n");
        return;
    }

    printf("\n========== CARTAO DE EMBARQUE ==========\n");
    printf("Numero do assento: %d\n", numeroAssento);

    if (setorFumante) {
        printf("Setor: fumante\n");
    } else {
        printf("Setor: nao fumante\n");
    }

    printf("========================================\n\n");
}

static void imprimirProximoVoo(void)
{
    printf("Próximo voo sai em 3 horas.\n\n");
}

static void exibirMenu(void)
{
    printf("Favor digitar 1 para \"fumante\"\n");
    printf("Favor digitar 2 para \"nao fumante\"\n");
    printf("Favor digitar 0 para encerrar o sistema\n");
}

static int confirmarSetorDoAssento(int indiceAssento, int setorFumante)
{
    if (!indiceAssentoValido(indiceAssento)) {
        return 0;
    }

    if (setorFumante) {
        return assentoPertenceAoSetorFumante(indiceAssento);
    }

    return assentoPertenceAoSetorNaoFumante(indiceAssento);
}

static ResultadoReserva reservarViaApi(int assentos[CAPACIDADE], int opcao, int aceitaAlternativa, int numeroAssento)
{
    ResultadoReserva resultado;
    int inicioPreferido;
    int fimPreferido;
    int inicioAlternativo;
    int fimAlternativo;
    int setorPreferidoFumante;
    int setorAlternativoFumante;
    int indiceAssento;
    int reservaEspecifica;

    resultado.codigo = RESERVA_ERRO;
    resultado.assento = 0;
    resultado.setor_fumante = 0;
    resultado.setor_alternativo_fumante = 0;
    resultado.setor_alternativo_disponivel = 0;
    resultado.mensagem = "Erro interno.";

    if (opcao != OPCAO_FUMANTE && opcao != OPCAO_NAO_FUMANTE) {
        resultado.mensagem = "Opcao invalida para reserva.";
        return resultado;
    }

    normalizarEstadoAssentos(assentos);

    if (aviaoLotado(assentos)) {
        resultado.codigo = RESERVA_AVIAO_LOTADO;
        resultado.mensagem = "Todos os assentos estao ocupados.";
        return resultado;
    }

    if (opcao == OPCAO_FUMANTE) {
        inicioPreferido = SETOR_FUMANTE_INICIO;
        fimPreferido = SETOR_FUMANTE_FIM;
        inicioAlternativo = SETOR_NAO_FUMANTE_INICIO;
        fimAlternativo = SETOR_NAO_FUMANTE_FIM;
        setorPreferidoFumante = 1;
        setorAlternativoFumante = 0;
    } else {
        inicioPreferido = SETOR_NAO_FUMANTE_INICIO;
        fimPreferido = SETOR_NAO_FUMANTE_FIM;
        inicioAlternativo = SETOR_FUMANTE_INICIO;
        fimAlternativo = SETOR_FUMANTE_FIM;
        setorPreferidoFumante = 0;
        setorAlternativoFumante = 1;
    }

    reservaEspecifica = numeroAssento > 0;

    if (reservaEspecifica) {
        if (!numeroAssentoValido(numeroAssento)) {
            resultado.codigo = RESERVA_ASSENTO_INVALIDO;
            resultado.mensagem = "Numero de assento invalido. Use de 1 a 10.";
            return resultado;
        }

        indiceAssento = numeroAssento - 1;

        if (!confirmarSetorDoAssento(indiceAssento, setorPreferidoFumante)) {
            resultado.codigo = RESERVA_ASSENTO_INVALIDO;
            resultado.mensagem = "Assento nao pertence ao setor escolhido.";
            return resultado;
        }

        if (!assentoEstaLivre(assentos, indiceAssento)) {
            resultado.codigo = RESERVA_ASSENTO_OCUPADO;
            resultado.mensagem = "Assento ja esta ocupado.";
            return resultado;
        }

        if (!reservarAssento(assentos, indiceAssento)) {
            resultado.mensagem = "Nao foi possivel reservar o assento.";
            return resultado;
        }

        resultado.codigo = RESERVA_OK;
        resultado.assento = numeroAssento;
        resultado.setor_fumante = setorPreferidoFumante;
        resultado.mensagem = "Reserva realizada com sucesso.";
        return resultado;
    }

    if (tentarReservarNoSetor(assentos, inicioPreferido, fimPreferido, &indiceAssento)) {
        if (!confirmarSetorDoAssento(indiceAssento, setorPreferidoFumante)) {
            assentos[indiceAssento] = ASSENTO_LIVRE;
            resultado.mensagem = "Erro interno ao validar setor.";
            return resultado;
        }

        resultado.codigo = RESERVA_OK;
        resultado.assento = indiceAssento + 1;
        resultado.setor_fumante = setorPreferidoFumante;
        resultado.mensagem = "Reserva realizada com sucesso.";
        return resultado;
    }

    resultado.setor_alternativo_fumante = setorAlternativoFumante;
    resultado.setor_alternativo_disponivel = !setorLotado(assentos, inicioAlternativo, fimAlternativo);

    if (aceitaAlternativa < 0) {
        resultado.codigo = RESERVA_SETOR_LOTADO;
        if (setorPreferidoFumante) {
            resultado.mensagem = "O setor de fumantes esta lotado.";
        } else {
            resultado.mensagem = "O setor de nao fumantes esta lotado.";
        }
        return resultado;
    }

    if (!aceitaAlternativa) {
        resultado.codigo = RESERVA_PROXIMO_VOO;
        resultado.mensagem = "Próximo voo sai em 3 horas.";
        return resultado;
    }

    if (!resultado.setor_alternativo_disponivel) {
        resultado.codigo = RESERVA_PROXIMO_VOO;
        resultado.mensagem = "Próximo voo sai em 3 horas.";
        return resultado;
    }

    if (!tentarReservarNoSetor(assentos, inicioAlternativo, fimAlternativo, &indiceAssento)) {
        resultado.codigo = RESERVA_PROXIMO_VOO;
        resultado.mensagem = "Próximo voo sai em 3 horas.";
        return resultado;
    }

    if (!confirmarSetorDoAssento(indiceAssento, setorAlternativoFumante)) {
        assentos[indiceAssento] = ASSENTO_LIVRE;
        resultado.mensagem = "Erro interno ao validar setor alternativo.";
        return resultado;
    }

    resultado.codigo = RESERVA_OK;
    resultado.assento = indiceAssento + 1;
    resultado.setor_fumante = setorAlternativoFumante;
    resultado.mensagem = "Reserva realizada no setor alternativo.";
    return resultado;
}

static int processarReserva(int assentos[CAPACIDADE], int opcao)
{
    int inicioPreferido;
    int fimPreferido;
    int inicioAlternativo;
    int fimAlternativo;
    int setorPreferidoFumante;
    int setorAlternativoFumante;
    int indiceAssento;
    int aceitaAlternativa;
    int resultadoLeitura;

    if (opcao != OPCAO_FUMANTE && opcao != OPCAO_NAO_FUMANTE) {
        printf("Opcao invalida para reserva.\n\n");
        return 0;
    }

    normalizarEstadoAssentos(assentos);

    if (opcao == OPCAO_FUMANTE) {
        inicioPreferido = SETOR_FUMANTE_INICIO;
        fimPreferido = SETOR_FUMANTE_FIM;
        inicioAlternativo = SETOR_NAO_FUMANTE_INICIO;
        fimAlternativo = SETOR_NAO_FUMANTE_FIM;
        setorPreferidoFumante = 1;
        setorAlternativoFumante = 0;
    } else {
        inicioPreferido = SETOR_NAO_FUMANTE_INICIO;
        fimPreferido = SETOR_NAO_FUMANTE_FIM;
        inicioAlternativo = SETOR_FUMANTE_INICIO;
        fimAlternativo = SETOR_FUMANTE_FIM;
        setorPreferidoFumante = 0;
        setorAlternativoFumante = 1;
    }

    if (tentarReservarNoSetor(assentos, inicioPreferido, fimPreferido, &indiceAssento)) {
        if (!confirmarSetorDoAssento(indiceAssento, setorPreferidoFumante)) {
            assentos[indiceAssento] = ASSENTO_LIVRE;
            printf("Erro interno ao validar setor. Tente novamente.\n\n");
            return 0;
        }

        imprimirCartaoEmbarque(indiceAssento + 1, setorPreferidoFumante);
        return 1;
    }

    if (setorPreferidoFumante) {
        printf("O setor de fumantes esta lotado.\n");
        resultadoLeitura = lerSimNao("Deseja um assento no setor de nao fumantes? (s/n): ", &aceitaAlternativa);
    } else {
        printf("O setor de nao fumantes esta lotado.\n");
        resultadoLeitura = lerSimNao("Deseja um assento no setor de fumantes? (s/n): ", &aceitaAlternativa);
    }

    if (resultadoLeitura == LEITURA_EOF) {
        printf("\nEntrada encerrada.\n");
        return -1;
    }

    if (!aceitaAlternativa) {
        imprimirProximoVoo();
        return 0;
    }

    if (setorLotado(assentos, inicioAlternativo, fimAlternativo)) {
        imprimirProximoVoo();
        return 0;
    }

    if (!tentarReservarNoSetor(assentos, inicioAlternativo, fimAlternativo, &indiceAssento)) {
        imprimirProximoVoo();
        return 0;
    }

    if (!confirmarSetorDoAssento(indiceAssento, setorAlternativoFumante)) {
        assentos[indiceAssento] = ASSENTO_LIVRE;
        printf("Erro interno ao validar setor alternativo. Tente novamente.\n\n");
        return 0;
    }

    imprimirCartaoEmbarque(indiceAssento + 1, setorAlternativoFumante);
    return 1;
}

#ifdef RESERVA_HTTP

#define HTTP_PORTA 8080
#define HTTP_BUFFER 8192
#define FRONTEND_DIR "frontend"

static int contarAssentosLivres(const int assentos[CAPACIDADE]);

static int indiceVooPorId(int id)
{
    int indice;

    for (indice = 0; indice < MAX_VOOS; indice++) {
        if (voos[indice].id == id) {
            return indice;
        }
    }

    return -1;
}

static const char *nomeSetor(int setorFumante)
{
    return setorFumante ? "fumante" : "nao fumante";
}

static int extrairIntJson(const char *json, const char *chave, int *valor)
{
    char padrao[64];
    const char *posicao;
    int encontrado;

    snprintf(padrao, sizeof(padrao), "\"%s\"", chave);
    posicao = strstr(json, padrao);
    if (posicao == NULL) {
        return 0;
    }

    posicao = strchr(posicao, ':');
    if (posicao == NULL) {
        return 0;
    }

    posicao++;
    while (*posicao == ' ' || *posicao == '\t') {
        posicao++;
    }

    encontrado = sscanf(posicao, "%d", valor);
    return encontrado == 1;
}

static int extrairBoolJson(const char *json, const char *chave, int *valor)
{
    char padrao[64];
    const char *posicao;

    snprintf(padrao, sizeof(padrao), "\"%s\"", chave);
    posicao = strstr(json, padrao);
    if (posicao == NULL) {
        return 0;
    }

    posicao = strchr(posicao, ':');
    if (posicao == NULL) {
        return 0;
    }

    posicao++;
    while (*posicao == ' ' || *posicao == '\t') {
        posicao++;
    }

    if (strncmp(posicao, "true", 4) == 0) {
        *valor = 1;
        return 1;
    }

    if (strncmp(posicao, "false", 5) == 0) {
        *valor = 0;
        return 1;
    }

    return 0;
}

static const char *tipoMime(const char *caminho)
{
    const char *extensao = strrchr(caminho, '.');

    if (extensao == NULL) {
        return "application/octet-stream";
    }

    if (strcmp(extensao, ".html") == 0) {
        return "text/html; charset=utf-8";
    }
    if (strcmp(extensao, ".css") == 0) {
        return "text/css; charset=utf-8";
    }
    if (strcmp(extensao, ".js") == 0) {
        return "application/javascript; charset=utf-8";
    }
    if (strcmp(extensao, ".json") == 0) {
        return "application/json; charset=utf-8";
    }
    if (strcmp(extensao, ".svg") == 0) {
        return "image/svg+xml";
    }

    return "application/octet-stream";
}

static const char *fraseStatusHttp(int status)
{
    switch (status) {
        case 200: return "OK";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 500: return "Internal Server Error";
        default: return "OK";
    }
}

static void enviarResposta(int cliente, int status, const char *tipo, const char *corpo)
{
    char cabecalho[512];
    size_t tamanho = corpo != NULL ? strlen(corpo) : 0;

    snprintf(cabecalho, sizeof(cabecalho),
             "HTTP/1.1 %d %s\r\n"
             "Content-Type: %s\r\n"
             "Content-Length: %zu\r\n"
             "Access-Control-Allow-Origin: *\r\n"
             "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
             "Access-Control-Allow-Headers: Content-Type\r\n"
             "Connection: close\r\n\r\n",
             status, fraseStatusHttp(status), tipo, tamanho);

    send(cliente, cabecalho, strlen(cabecalho), 0);
    if (corpo != NULL && tamanho > 0) {
        send(cliente, corpo, tamanho, 0);
    }
}

static void responderJson(int cliente, int status, const char *json)
{
    enviarResposta(cliente, status, "application/json; charset=utf-8", json);
}

static void responderAssentos(int cliente, int idVoo)
{
    char json[640];
    char lista[128];
    int indice;
    int offset = 0;
    int indiceVoo = indiceVooPorId(idVoo);

    if (indiceVoo < 0) {
        responderJson(cliente, 404, "{\"sucesso\":false,\"mensagem\":\"Voo nao encontrado.\"}");
        return;
    }

    normalizarEstadoAssentos(voos[indiceVoo].assentos);

    for (indice = 0; indice < CAPACIDADE; indice++) {
        offset += snprintf(lista + offset, sizeof(lista) - (size_t)offset,
                           "%s%d", indice > 0 ? "," : "", voos[indiceVoo].assentos[indice]);
    }

    snprintf(json, sizeof(json),
             "{\"voo\":%d,\"destino\":\"%s\",\"dia\":\"%s\",\"horario\":\"%s\","
             "\"assentos\":[%s],\"capacidade\":%d,\"aviao_lotado\":%s,"
             "\"fumante_inicio\":1,\"fumante_fim\":5,\"naofumante_inicio\":6,\"naofumante_fim\":10}",
             voos[indiceVoo].id, voos[indiceVoo].destino, voos[indiceVoo].dia,
             voos[indiceVoo].horario, lista, CAPACIDADE,
             aviaoLotado(voos[indiceVoo].assentos) ? "true" : "false");

    responderJson(cliente, 200, json);
}

static void responderVoos(int cliente)
{
    char json[2048];
    char lista[1536];
    int indice;
    int offset = 0;
    int vagas;

    offset += snprintf(lista + offset, sizeof(lista) - (size_t)offset, "[");

    for (indice = 0; indice < MAX_VOOS; indice++) {
        normalizarEstadoAssentos(voos[indice].assentos);
        vagas = contarAssentosLivres(voos[indice].assentos);

        offset += snprintf(lista + offset, sizeof(lista) - (size_t)offset,
                           "%s{\"id\":%d,\"destino\":\"%s\",\"dia\":\"%s\",\"horario\":\"%s\","
                           "\"vagas_livres\":%d,\"capacidade\":%d,\"lotado\":%s}",
                           indice > 0 ? "," : "",
                           voos[indice].id,
                           voos[indice].destino,
                           voos[indice].dia,
                           voos[indice].horario,
                           vagas,
                           CAPACIDADE,
                           aviaoLotado(voos[indice].assentos) ? "true" : "false");
    }

    offset += snprintf(lista + offset, sizeof(lista) - (size_t)offset, "]");
    snprintf(json, sizeof(json), "{\"voos\":%s}", lista);
    responderJson(cliente, 200, json);
}

static void responderReserva(int cliente, const char *corpo)
{
    char json[768];
    int setor = 0;
    int assento = 0;
    int idVoo = 1;
    int indiceVoo;
    int aceitaAlternativa = -1;
    int temAceita = 0;
    int temAssento = 0;
    int temVoo = 0;
    ResultadoReserva resultado;

    if (corpo == NULL || !extrairIntJson(corpo, "setor", &setor)) {
        responderJson(cliente, 400, "{\"sucesso\":false,\"mensagem\":\"Campo setor obrigatorio (1 ou 2).\"}");
        return;
    }

    if (setor != OPCAO_FUMANTE && setor != OPCAO_NAO_FUMANTE) {
        responderJson(cliente, 400, "{\"sucesso\":false,\"mensagem\":\"Setor invalido. Use 1 ou 2.\"}");
        return;
    }

    temVoo = extrairIntJson(corpo, "voo", &idVoo);
    if (!temVoo) {
        idVoo = 1;
    }

    indiceVoo = indiceVooPorId(idVoo);
    if (indiceVoo < 0) {
        responderJson(cliente, 404, "{\"sucesso\":false,\"mensagem\":\"Voo nao encontrado.\"}");
        return;
    }

    temAssento = extrairIntJson(corpo, "assento", &assento);
    if (!temAssento) {
        assento = 0;
    }

    temAceita = extrairBoolJson(corpo, "aceita_alternativa", &aceitaAlternativa);
    if (!temAceita) {
        aceitaAlternativa = -1;
    }

    resultado = reservarViaApi(voos[indiceVoo].assentos, setor, aceitaAlternativa, assento);

    if (resultado.codigo == RESERVA_OK) {
        snprintf(json, sizeof(json),
                 "{\"sucesso\":true,\"voo\":%d,\"assento\":%d,\"setor\":\"%s\",\"mensagem\":\"%s\"}",
                 voos[indiceVoo].id, resultado.assento, nomeSetor(resultado.setor_fumante),
                 resultado.mensagem);
        responderJson(cliente, 200, json);
        return;
    }

    if (resultado.codigo == RESERVA_SETOR_LOTADO) {
        snprintf(json, sizeof(json),
                 "{\"sucesso\":false,\"codigo\":\"SETOR_LOTADO\",\"mensagem\":\"%s\","
                 "\"setor_solicitado\":%d,\"setor_alternativo\":\"%s\","
                 "\"setor_alternativo_disponivel\":%s}",
                 resultado.mensagem, setor, nomeSetor(resultado.setor_alternativo_fumante),
                 resultado.setor_alternativo_disponivel ? "true" : "false");
        responderJson(cliente, 200, json);
        return;
    }

    if (resultado.codigo == RESERVA_PROXIMO_VOO) {
        snprintf(json, sizeof(json),
                 "{\"sucesso\":false,\"codigo\":\"PROXIMO_VOO\",\"mensagem\":\"%s\"}",
                 resultado.mensagem);
        responderJson(cliente, 200, json);
        return;
    }

    if (resultado.codigo == RESERVA_AVIAO_LOTADO) {
        snprintf(json, sizeof(json),
                 "{\"sucesso\":false,\"codigo\":\"AVIAO_LOTADO\",\"mensagem\":\"%s\"}",
                 resultado.mensagem);
        responderJson(cliente, 200, json);
        return;
    }

    if (resultado.codigo == RESERVA_ASSENTO_OCUPADO) {
        snprintf(json, sizeof(json),
                 "{\"sucesso\":false,\"codigo\":\"ASSENTO_OCUPADO\",\"mensagem\":\"%s\"}",
                 resultado.mensagem);
        responderJson(cliente, 200, json);
        return;
    }

    if (resultado.codigo == RESERVA_ASSENTO_INVALIDO) {
        snprintf(json, sizeof(json),
                 "{\"sucesso\":false,\"codigo\":\"ASSENTO_INVALIDO\",\"mensagem\":\"%s\"}",
                 resultado.mensagem);
        responderJson(cliente, 400, json);
        return;
    }

    snprintf(json, sizeof(json),
             "{\"sucesso\":false,\"codigo\":\"ERRO\",\"mensagem\":\"%s\"}",
             resultado.mensagem);
    responderJson(cliente, 500, json);
}

static void responderReset(int cliente, const char *corpo)
{
    int idVoo = 0;
    int indice;
    int indiceVoo;

    if (corpo != NULL && extrairIntJson(corpo, "voo", &idVoo) && idVoo > 0) {
        indiceVoo = indiceVooPorId(idVoo);
        if (indiceVoo < 0) {
            responderJson(cliente, 404, "{\"sucesso\":false,\"mensagem\":\"Voo nao encontrado.\"}");
            return;
        }

        inicializarAssentos(voos[indiceVoo].assentos);
        normalizarEstadoAssentos(voos[indiceVoo].assentos);
        responderJson(cliente, 200, "{\"sucesso\":true,\"mensagem\":\"Voo reiniciado.\"}");
        return;
    }

    for (indice = 0; indice < MAX_VOOS; indice++) {
        inicializarAssentos(voos[indice].assentos);
        normalizarEstadoAssentos(voos[indice].assentos);
    }

    responderJson(cliente, 200, "{\"sucesso\":true,\"mensagem\":\"Todos os voos foram reiniciados.\"}");
}

static void normalizarCaminho(const char *caminhoOriginal, char *caminhoLimpo, size_t tamanho)
{
    size_t indice = 0;

    while (caminhoOriginal[indice] != '\0' &&
           caminhoOriginal[indice] != '?' &&
           indice + 1 < tamanho) {
        caminhoLimpo[indice] = caminhoOriginal[indice];
        indice++;
    }

    caminhoLimpo[indice] = '\0';
}

static int caminhoSeguro(const char *caminhoRequisicao, char *caminhoFinal, size_t tamanhoFinal)
{
    const char *caminho = caminhoRequisicao;
    const char *arquivo;

    if (strncmp(caminho, "/..", 3) == 0 || strstr(caminho, "/../") != NULL) {
        return 0;
    }

    if (strcmp(caminho, "/") == 0 || strcmp(caminho, "/index.html") == 0) {
        snprintf(caminhoFinal, tamanhoFinal, "%s/index.html", FRONTEND_DIR);
        return 1;
    }

    if (caminho[0] == '/' && caminho[1] != '\0' && strchr(caminho + 1, '/') == NULL) {
        arquivo = caminho + 1;
        if (strchr(arquivo, '.') == NULL) {
            return 0;
        }
        snprintf(caminhoFinal, tamanhoFinal, "%s/%s", FRONTEND_DIR, arquivo);
        return 1;
    }

    return 0;
}

static void servirArquivoEstatico(int cliente, const char *caminhoRequisicao)
{
    char caminhoArquivo[512];
    FILE *arquivo;
    char *conteudo;
    long tamanhoArquivo;

    if (!caminhoSeguro(caminhoRequisicao, caminhoArquivo, sizeof(caminhoArquivo))) {
        enviarResposta(cliente, 404, "text/plain; charset=utf-8", "404 Not Found");
        return;
    }

    arquivo = fopen(caminhoArquivo, "rb");
    if (arquivo == NULL) {
        enviarResposta(cliente, 404, "text/plain; charset=utf-8", "404 Not Found");
        return;
    }

    if (fseek(arquivo, 0, SEEK_END) != 0) {
        fclose(arquivo);
        enviarResposta(cliente, 500, "text/plain; charset=utf-8", "Erro ao ler arquivo.");
        return;
    }

    tamanhoArquivo = ftell(arquivo);
    if (tamanhoArquivo < 0 || tamanhoArquivo > 1024 * 1024) {
        fclose(arquivo);
        enviarResposta(cliente, 500, "text/plain; charset=utf-8", "Arquivo invalido.");
        return;
    }

    rewind(arquivo);
    conteudo = (char *)malloc((size_t)tamanhoArquivo + 1);
    if (conteudo == NULL) {
        fclose(arquivo);
        enviarResposta(cliente, 500, "text/plain; charset=utf-8", "Erro de memoria.");
        return;
    }

    if (fread(conteudo, 1, (size_t)tamanhoArquivo, arquivo) != (size_t)tamanhoArquivo) {
        free(conteudo);
        fclose(arquivo);
        enviarResposta(cliente, 500, "text/plain; charset=utf-8", "Erro ao ler arquivo.");
        return;
    }

    conteudo[tamanhoArquivo] = '\0';
    fclose(arquivo);

    enviarResposta(cliente, 200, tipoMime(caminhoArquivo), conteudo);
    free(conteudo);
}

static void tratarRequisicao(int cliente, const char *requisicao)
{
    char metodo[16];
    char caminhoBruto[256];
    char caminho[256];
    const char *corpo;
    int contentLength = 0;
    const char *posicao;

    if (sscanf(requisicao, "%15s %255s", metodo, caminhoBruto) != 2) {
        enviarResposta(cliente, 400, "text/plain; charset=utf-8", "Requisicao invalida.");
        return;
    }

    normalizarCaminho(caminhoBruto, caminho, sizeof(caminho));

    if (strcmp(metodo, "OPTIONS") == 0) {
        enviarResposta(cliente, 204, "text/plain; charset=utf-8", "");
        return;
    }

    posicao = strstr(requisicao, "Content-Length:");
    if (posicao != NULL) {
        sscanf(posicao, "Content-Length: %d", &contentLength);
    }

    corpo = strstr(requisicao, "\r\n\r\n");
    if (corpo != NULL) {
        corpo += 4;
    }

    if (strcmp(caminho, "/api/voos") == 0) {
        if (strcmp(metodo, "GET") == 0) {
            responderVoos(cliente);
            return;
        }
        enviarResposta(cliente, 405, "text/plain; charset=utf-8", "Metodo nao permitido. Use GET.");
        return;
    }

    {
        int idVooAssentos = 0;

        if (sscanf(caminho, "/api/voos/%d/assentos", &idVooAssentos) == 1) {
            if (strcmp(metodo, "GET") == 0) {
                responderAssentos(cliente, idVooAssentos);
                return;
            }
            enviarResposta(cliente, 405, "text/plain; charset=utf-8", "Metodo nao permitido. Use GET.");
            return;
        }
    }

    if (strcmp(caminho, "/api/assentos") == 0) {
        if (strcmp(metodo, "GET") == 0) {
            responderAssentos(cliente, 1);
            return;
        }
        enviarResposta(cliente, 405, "text/plain; charset=utf-8", "Metodo nao permitido. Use GET.");
        return;
    }

    if (strcmp(caminho, "/api/reservar") == 0) {
        if (strcmp(metodo, "POST") != 0) {
            enviarResposta(cliente, 405, "text/plain; charset=utf-8", "Metodo nao permitido. Use POST.");
            return;
        }
        if (corpo == NULL || (contentLength > 0 && (int)strlen(corpo) < contentLength)) {
            responderJson(cliente, 400, "{\"sucesso\":false,\"mensagem\":\"Corpo JSON invalido.\"}");
            return;
        }
        responderReserva(cliente, corpo);
        return;
    }

    if (strcmp(caminho, "/api/reset") == 0) {
        if (strcmp(metodo, "POST") != 0) {
            enviarResposta(cliente, 405, "text/plain; charset=utf-8", "Metodo nao permitido. Use POST.");
            return;
        }
        responderReset(cliente, corpo);
        return;
    }

    if (strcmp(metodo, "GET") == 0) {
        if (strcmp(caminho, "/favicon.ico") == 0) {
            enviarResposta(cliente, 204, "image/x-icon", "");
            return;
        }
        servirArquivoEstatico(cliente, caminho);
        return;
    }

    enviarResposta(cliente, 404, "text/plain; charset=utf-8", "404 Not Found");
}

static int executarServidorHttp(int porta)
{
    int servidor;
    int cliente;
    struct sockaddr_in enderecoServidor;
    struct sockaddr_in enderecoCliente;
    socklen_t tamanhoCliente = sizeof(enderecoCliente);
    char buffer[HTTP_BUFFER];
    ssize_t bytesLidos;
    int opt = 1;
    int indice;

    for (indice = 0; indice < MAX_VOOS; indice++) {
        normalizarEstadoAssentos(voos[indice].assentos);
    }

    servidor = socket(AF_INET, SOCK_STREAM, 0);
    if (servidor < 0) {
        perror("socket");
        return 1;
    }

    setsockopt(servidor, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&enderecoServidor, 0, sizeof(enderecoServidor));
    enderecoServidor.sin_family = AF_INET;
    enderecoServidor.sin_addr.s_addr = htonl(INADDR_ANY);
    enderecoServidor.sin_port = htons((uint16_t)porta);

    if (bind(servidor, (struct sockaddr *)&enderecoServidor, sizeof(enderecoServidor)) < 0) {
        perror("bind");
        close(servidor);
        return 1;
    }

    if (listen(servidor, 8) < 0) {
        perror("listen");
        close(servidor);
        return 1;
    }

    printf("=== Servidor HTTP ===\n");
    printf("Porta: %d\n", porta);
    printf("Frontend: http://0.0.0.0:%d\n", porta);
    printf("API voos:    GET  http://0.0.0.0:%d/api/voos\n", porta);
    printf("API assentos: GET  http://0.0.0.0:%d/api/voos/{id}/assentos\n", porta);
    printf("API reservar: POST http://127.0.0.1:%d/api/reservar\n", porta);
    printf("API reset:    POST http://127.0.0.1:%d/api/reset\n", porta);
    printf("Pressione Ctrl+C para encerrar.\n\n");

    while (1) {
        cliente = accept(servidor, (struct sockaddr *)&enderecoCliente, &tamanhoCliente);
        if (cliente < 0) {
            perror("accept");
            continue;
        }

        bytesLidos = recv(cliente, buffer, sizeof(buffer) - 1, 0);
        if (bytesLidos <= 0) {
            close(cliente);
            continue;
        }

        buffer[bytesLidos] = '\0';
        tratarRequisicao(cliente, buffer);
        close(cliente);
    }

    close(servidor);
    return 0;
}

static int obterPortaPadrao(void)
{
    const char *portaEnv = getenv("PORT");

    if (portaEnv != NULL && portaEnv[0] != '\0') {
        int porta = atoi(portaEnv);

        if (porta > 0 && porta <= 65535) {
            return porta;
        }
    }

    return HTTP_PORTA;
}

static int modoServidor(int argc, char *argv[])
{
    int porta = obterPortaPadrao();
    int indice;

    for (indice = 1; indice < argc; indice++) {
        if (strcmp(argv[indice], "--http") == 0 || strcmp(argv[indice], "server") == 0) {
            continue;
        }

        if (strcmp(argv[indice], "--porta") == 0 && indice + 1 < argc) {
            porta = atoi(argv[indice + 1]);
            indice++;
            continue;
        }

        return 0;
    }

    return executarServidorHttp(porta);
}

#endif /* RESERVA_HTTP */

/* ===================== Leitura de texto e CPF ===================== */

static void removerQuebraDeLinha(char *texto)
{
    size_t tamanho;

    if (texto == NULL) {
        return;
    }

    tamanho = strlen(texto);

    while (tamanho > 0 && (texto[tamanho - 1] == '\n' || texto[tamanho - 1] == '\r')) {
        texto[tamanho - 1] = '\0';
        tamanho--;
    }
}

static int lerTexto(const char *mensagem, char *destino, int tamanho)
{
    if (destino == NULL || tamanho <= 0) {
        return LEITURA_INVALIDA;
    }

    while (1) {
        if (mensagem != NULL && mensagem[0] != '\0') {
            printf("%s", mensagem);
        }

        if (fgets(destino, tamanho, stdin) == NULL) {
            return LEITURA_EOF;
        }

        removerQuebraDeLinha(destino);

        if (destino[0] == '\0') {
            printf("Entrada invalida. O campo nao pode ficar em branco.\n");
            continue;
        }

        return LEITURA_OK;
    }
}

static int cpfValido(const char *cpf)
{
    int indice;
    int tamanho;

    if (cpf == NULL) {
        return 0;
    }

    tamanho = (int) strlen(cpf);
    if (tamanho != 11) {
        return 0;
    }

    for (indice = 0; indice < tamanho; indice++) {
        if (!isdigit((unsigned char) cpf[indice])) {
            return 0;
        }
    }

    return 1;
}

/* Observacao: aqui so validamos o formato (11 digitos numericos).
   Nao implementamos o calculo dos digitos verificadores do CPF real. */
static int lerCpf(const char *mensagem, char *destino, int tamanho)
{
    int resultadoLeitura;

    while (1) {
        resultadoLeitura = lerTexto(mensagem, destino, tamanho);

        if (resultadoLeitura != LEITURA_OK) {
            return resultadoLeitura;
        }

        if (cpfValido(destino)) {
            return LEITURA_OK;
        }

        printf("CPF invalido. Digite somente os 11 numeros, sem pontos ou tracos.\n");
    }
}

/* ===================== Voos ===================== */

static int contarAssentosLivres(const int assentos[CAPACIDADE])
{
    int indice;
    int total = 0;

    for (indice = 0; indice < CAPACIDADE; indice++) {
        if (assentoEstaLivre(assentos, indice)) {
            total++;
        }
    }

    return total;
}

static void listarVoos(void)
{
    int indice;

    printf("\n========== VOOS DISPONIVEIS ==========\n");

    for (indice = 0; indice < MAX_VOOS; indice++) {
        normalizarEstadoAssentos(voos[indice].assentos);

        printf("%d - Destino: %-20s Dia: %s  Horario: %s  Vagas: %d/%d\n",
               voos[indice].id,
               voos[indice].destino,
               voos[indice].dia,
               voos[indice].horario,
               contarAssentosLivres(voos[indice].assentos),
               CAPACIDADE);
    }

    printf("=======================================\n\n");
}

static int escolherVoo(void)
{
    int opcao;
    int resultadoLeitura;
    int indice;

    listarVoos();

    resultadoLeitura = lerInteiro("Escolha o numero do voo desejado: ", 1, MAX_VOOS, &opcao);

    if (resultadoLeitura != LEITURA_OK) {
        return -1;
    }

    for (indice = 0; indice < MAX_VOOS; indice++) {
        if (voos[indice].id == opcao) {
            return indice;
        }
    }

    return -1;
}

static void exibirAssentosVoo(const Voo *voo)
{
    int indice;

    if (voo == NULL) {
        return;
    }

    printf("\nMapa de assentos do voo %d (%s):\n", voo->id, voo->destino);

    for (indice = 0; indice < CAPACIDADE; indice++) {
        printf("  Assento %2d: %s\n", indice + 1,
               assentoEstaLivre(voo->assentos, indice) ? "livre" : "ocupado");
    }

    printf("\n");
}

static int escolherAssentoDisponivel(const Voo *voo)
{
    int numeroAssento;
    int resultadoLeitura;

    if (voo == NULL) {
        return -1;
    }

    while (1) {
        exibirAssentosVoo(voo);

        resultadoLeitura = lerInteiro("Escolha o numero do assento: ", 1, CAPACIDADE, &numeroAssento);

        if (resultadoLeitura != LEITURA_OK) {
            return -1;
        }

        if (assentoEstaLivre(voo->assentos, numeroAssento - 1)) {
            return numeroAssento;
        }

        printf("Esse assento ja esta ocupado. Escolha outro.\n");
    }
}

/* ===================== Passageiro ===================== */

static int lerGenero(char *destino, int tamanho)
{
    int opcao;
    int resultadoLeitura;

    if (destino == NULL || tamanho <= 0) {
        return LEITURA_INVALIDA;
    }

    printf("Genero:\n");
    printf("  1 - Feminino\n");
    printf("  2 - Masculino\n");
    printf("  3 - Outro\n");
    printf("  4 - Prefiro nao informar\n");

    resultadoLeitura = lerInteiro("Opcao: ", 1, 4, &opcao);

    if (resultadoLeitura != LEITURA_OK) {
        return resultadoLeitura;
    }

    switch (opcao) {
        case 1: strncpy(destino, "Feminino", (size_t) tamanho - 1); break;
        case 2: strncpy(destino, "Masculino", (size_t) tamanho - 1); break;
        case 3: strncpy(destino, "Outro", (size_t) tamanho - 1); break;
        default: strncpy(destino, "Nao informado", (size_t) tamanho - 1); break;
    }

    destino[tamanho - 1] = '\0';
    return LEITURA_OK;
}

static int lerDadosPassageiro(Passageiro *passageiro)
{
    int resultadoLeitura;

    if (passageiro == NULL) {
        return LEITURA_INVALIDA;
    }

    printf("\n----- Dados do passageiro -----\n");

    resultadoLeitura = lerTexto("Nome completo: ", passageiro->nomeCompleto, TAM_NOME);
    if (resultadoLeitura != LEITURA_OK) {
        return resultadoLeitura;
    }

    resultadoLeitura = lerCpf("CPF (somente numeros): ", passageiro->cpf, TAM_CPF);
    if (resultadoLeitura != LEITURA_OK) {
        return resultadoLeitura;
    }

    resultadoLeitura = lerGenero(passageiro->genero, TAM_GENERO);
    if (resultadoLeitura != LEITURA_OK) {
        return resultadoLeitura;
    }

    resultadoLeitura = lerTexto("Telefone: ", passageiro->telefone, TAM_TELEFONE);
    if (resultadoLeitura != LEITURA_OK) {
        return resultadoLeitura;
    }

    return LEITURA_OK;
}

/* ===================== Resumo, confirmacao e registro ===================== */

static void exibirResumoReserva(const Voo *voo, const Passageiro *passageiro, int numeroAssento)
{
    if (voo == NULL || passageiro == NULL) {
        return;
    }

    printf("\n================ RESUMO DA RESERVA ================\n");
    printf("Voo: %d\n", voo->id);
    printf("Destino: %s\n", voo->destino);
    printf("Dia: %s\n", voo->dia);
    printf("Horario: %s\n", voo->horario);
    printf("Assento: %d\n", numeroAssento);
    printf("-----------------------------------------------------\n");
    printf("Nome completo: %s\n", passageiro->nomeCompleto);
    printf("CPF: %s\n", passageiro->cpf);
    printf("Genero: %s\n", passageiro->genero);
    printf("Telefone: %s\n", passageiro->telefone);
    printf("=====================================================\n\n");
}

static int registrarReserva(int idVoo, int numeroAssento, const Passageiro *passageiro)
{
    if (passageiro == NULL || totalReservas >= MAX_RESERVAS) {
        return 0;
    }

    bancoReservas[totalReservas].idVoo = idVoo;
    bancoReservas[totalReservas].numeroAssento = numeroAssento;
    bancoReservas[totalReservas].passageiro = *passageiro;
    totalReservas++;

    return 1;
}

static void imprimirConfirmacaoFinal(const Voo *voo, const Passageiro *passageiro, int numeroAssento)
{
    if (voo == NULL || passageiro == NULL) {
        return;
    }

    printf("\n***************** RESERVA CONFIRMADA *****************\n");
    printf("%s, sua reserva para %s foi confirmada com sucesso!\n",
           passageiro->nomeCompleto, voo->destino);
    printf("Voo %d | Dia %s | Horario %s | Assento %d\n",
           voo->id, voo->dia, voo->horario, numeroAssento);
    printf("*******************************************************\n\n");
}

static void fluxoCompletoReserva(void)
{
    int indiceVoo;
    int numeroAssento;
    Passageiro passageiro;
    int resultadoLeitura;
    int opcaoConfirmacao;
    int decidido = 0;

    indiceVoo = escolherVoo();
    if (indiceVoo == -1) {
        printf("\nNao foi possivel selecionar um voo. Operacao cancelada.\n\n");
        return;
    }

    numeroAssento = escolherAssentoDisponivel(&voos[indiceVoo]);
    if (numeroAssento == -1) {
        printf("\nNao foi possivel escolher um assento. Operacao cancelada.\n\n");
        return;
    }

    resultadoLeitura = lerDadosPassageiro(&passageiro);
    if (resultadoLeitura != LEITURA_OK) {
        printf("\nCadastro interrompido. Operacao cancelada.\n\n");
        return;
    }

    while (!decidido) {
        exibirResumoReserva(&voos[indiceVoo], &passageiro, numeroAssento);

        printf("1 - Confirmar reserva\n");
        printf("2 - Editar dados do formulario\n");
        printf("0 - Cancelar reserva\n");

        resultadoLeitura = lerInteiro("Opcao: ", 0, 2, &opcaoConfirmacao);

        if (resultadoLeitura != LEITURA_OK) {
            printf("\nOperacao cancelada.\n\n");
            return;
        }

        if (opcaoConfirmacao == 0) {
            printf("\nReserva cancelada.\n\n");
            return;
        }

        if (opcaoConfirmacao == 2) {
            resultadoLeitura = lerDadosPassageiro(&passageiro);
            if (resultadoLeitura != LEITURA_OK) {
                printf("\nCadastro interrompido. Operacao cancelada.\n\n");
                return;
            }
            continue;
        }

        decidido = 1;
    }

    if (!reservarAssento(voos[indiceVoo].assentos, numeroAssento - 1)) {
        printf("\nO assento foi ocupado por outro passageiro enquanto voce preenchia os dados. Tente novamente.\n\n");
        return;
    }

    registrarReserva(voos[indiceVoo].id, numeroAssento, &passageiro);
    imprimirConfirmacaoFinal(&voos[indiceVoo], &passageiro, numeroAssento);
}

/* ===================== Consulta por CPF ===================== */

static void consultarReservasPorCpf(void)
{
    char cpf[TAM_CPF];
    int resultadoLeitura;
    int indice;
    int encontrou = 0;

    resultadoLeitura = lerCpf("Digite o CPF para consulta (somente numeros): ", cpf, TAM_CPF);

    if (resultadoLeitura != LEITURA_OK) {
        printf("\nConsulta cancelada.\n\n");
        return;
    }

    printf("\n========== RESERVAS ENCONTRADAS ==========\n");

    for (indice = 0; indice < totalReservas; indice++) {
        if (strcmp(bancoReservas[indice].passageiro.cpf, cpf) == 0) {
            int v;
            const Voo *voo = NULL;

            for (v = 0; v < MAX_VOOS; v++) {
                if (voos[v].id == bancoReservas[indice].idVoo) {
                    voo = &voos[v];
                    break;
                }
            }

            printf("Passageiro: %s\n", bancoReservas[indice].passageiro.nomeCompleto);

            if (voo != NULL) {
                printf("Voo %d | Destino: %s | Dia: %s | Horario: %s | Assento: %d\n\n",
                       voo->id, voo->destino, voo->dia, voo->horario,
                       bancoReservas[indice].numeroAssento);
            } else {
                printf("Voo %d (dados do voo nao encontrados) | Assento: %d\n\n",
                       bancoReservas[indice].idVoo, bancoReservas[indice].numeroAssento);
            }

            encontrou = 1;
        }
    }

    if (!encontrou) {
        printf("Nenhuma reserva encontrada para o CPF informado.\n");
    }

    printf("===========================================\n\n");
}

static int modoTerminal(void)
{
    int assentos[CAPACIDADE];
    int opcao;
    int resultadoLeitura;
    int resultadoReserva;
    int continuar = 1;

    inicializarAssentos(assentos);
    normalizarEstadoAssentos(assentos);

    printf("=== Sistema de Reserva Aerea Inteligente ===\n");
    printf("Capacidade do aviao: %d assentos\n", CAPACIDADE);
    printf("Assentos 1-5: fumante | Assentos 6-10: nao fumante\n\n");

    while (continuar) {
        normalizarEstadoAssentos(assentos);

        if (aviaoLotado(assentos)) {
            printf("Todos os assentos estao ocupados.\n");
            imprimirProximoVoo();
            break;
        }

        exibirMenu();
        resultadoLeitura = lerInteiro("Opcao: ", OPCAO_ENCERRAR, OPCAO_NAO_FUMANTE, &opcao);

        if (resultadoLeitura == LEITURA_EOF) {
            printf("\nEntrada encerrada.\n");
            break;
        }

        if (opcao == OPCAO_ENCERRAR) {
            printf("Sistema encerrado.\n");
            break;
        }

        resultadoReserva = processarReserva(assentos, opcao);

        if (resultadoReserva == -1) {
            continuar = 0;
        }
    }

    return 0;
}

/* ===================== Menu principal ===================== */

static void exibirMenuPrincipal(void)
{
    printf("=== Sistema de Reserva Aerea ===\n");
    printf("1 - Reserva simples por setor (versao original)\n");
    printf("2 - Reserva completa (escolher voo, assento e dados do passageiro)\n");
    printf("3 - Consultar reservas pelo CPF\n");
    printf("0 - Sair\n");
}

static int modoPrincipal(void)
{
    int opcao;
    int resultadoLeitura;
    int continuar = 1;

    while (continuar) {
        exibirMenuPrincipal();
        resultadoLeitura = lerInteiro("Opcao: ", 0, 3, &opcao);

        if (resultadoLeitura == LEITURA_EOF) {
            printf("\nEntrada encerrada.\n");
            break;
        }

        if (resultadoLeitura != LEITURA_OK) {
            continue;
        }

        switch (opcao) {
            case 0:
                printf("Sistema encerrado.\n");
                continuar = 0;
                break;
            case 1:
                modoTerminal();
                break;
            case 2:
                fluxoCompletoReserva();
                break;
            case 3:
                consultarReservasPorCpf();
                break;
            default:
                break;
        }
    }

    return 0;
}

int main(int argc, char *argv[])
{
#ifdef RESERVA_HTTP
    int indice;

    for (indice = 1; indice < argc; indice++) {
        if (strcmp(argv[indice], "--http") == 0 || strcmp(argv[indice], "server") == 0) {
            return modoServidor(argc, argv);
        }
    }
#endif

    return modoPrincipal();
}
