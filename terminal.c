/* =============================================================================
 * PROJETO: Bíblia Digital Almeida 1911 em PT-BR (Domínio Público)
 *          Atualização Ortográfica e Gramatical realizada em 11/2026
 * OBJETIVO: Leitor de terminal para Android (Termux, ARM64). Mostra o menu,
 *           lê os capítulos (.md) e os exibe em páginas centralizadas, com
 *           layout responsivo (retrato/paisagem) e redesenho ao girar a tela.
 * TEXTO:   desde 28/11/2026 a limpeza do Markdown e a atualização ortográfica
 *          vêm do kernel da Bíblia (pasta kernel/): o mesmo texto usado nas
 *          outras versões, já com os nomes próprios e a revisão dos versículos.
 *          As regras de ortografia não ficam neste arquivo: elas são editadas
 *          no motor.biblia.c de origem (fora desta pasta) e o kernel é gerado
 *          de novo a partir dele (veja kernel/LEIAME.md).
 * AUTOR: Romulo CSR (GitHub: RomuloCSR)
 * AMBIENTE: Android ARM64 / Termux (clang) ou Android NDK
 * COMPILAR (Termux): clang -O2 terminal.c kernel/biblia_kernel.c -o motor.biblia
 * COMPILAR (NDK):    aarch64-linux-android24-clang -O2 -Wall -Wextra \
 *                    terminal.c kernel/biblia_kernel.c -o motor.biblia
 * =============================================================================
 */

#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <ctype.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <termios.h>

#include "kernel/biblia_kernel.h"

/* -----------------------------------------------------------------------------
 * 0. REDIMENSIONAMENTO DA TELA (SIGWINCH)
 *    O que faz: quando o celular gira (retrato/paisagem) ou a fonte muda, o
 *    Termux envia SIGWINCH; o manipulador só marca a flag redesenhar_tela.
 *    A leitura do teclado (ler_linha_entrada, seção 2) é interrompida pelo
 *    sinal (EINTR, sem SA_RESTART), vê a flag e a tela atual (menu, lista de
 *    livros ou página do capítulo) é desenhada de novo na nova largura.
 *    Por quê: o layout é calculado pela largura atual do terminal; antes a
 *    flag era marcada mas nunca lida, e a tela só mudava após o próximo ENTER.
 *    O manipulador não chama mais signal(): no Android e no Linux, signal()
 *    reinstala o sinal COM SA_RESTART, e a leitura não seria interrompida.
 *    Data: redesenho imediato implementado em 28/11/2026.
 *    Fonte: motor.biblia.c original deste repositório (commit c02b4f0) +
 *    revisão do código de 28/11/2026.
 * ----------------------------------------------------------------------------- */

// Variaveis globais para controle de redimensionamento
volatile sig_atomic_t redesenhar_tela = 0;
int LARGURA_PAGINA_ATUAL;
int LINHAS_POR_PAGINA_ATUAL;

// Manipulador de sinal para redimensionamento de janela (SIGWINCH):
// apenas marca a flag (seguro dentro de um manipulador de sinal)
void sigwinch_handler(int signum) {
    (void)signum;
    redesenhar_tela = 1;
}
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/ioctl.h>

#define MAX_LINHA 8192
#define LARGURA_PAGINA_MAX 74
#define LARGURA_PAGINA (obter_largura_pagina())

/* -----------------------------------------------------------------------------
 * CONSTANTES DE PÁGINA E CORES ANSI
 *    O que faz: limita a largura da página (máx. 74 colunas) e define cores
 *    suaves para versículos, títulos e bordas.
 *    Por quê: conforto de leitura na tela do celular.
 *    Data: mantido na conversão para o kernel em 28/11/2026.
 *    Fonte: motor.biblia.c original deste repositório.
 * ----------------------------------------------------------------------------- */

/* Códigos ANSI suaves para conforto de leitura */
#define COR_RESET   "\033[0m"
#define COR_NEGRITO "\033[1m"
#define COR_ITALICO "\033[3m"
#define COR_VERSO   "\033[1;36m"
#define COR_TITULO  "\033[1;33m"
#define COR_BORDA   "\033[36m"
#define COR_DIM     "\033[2m"

/* -----------------------------------------------------------------------------
 * 1. KERNEL DA BÍBLIA (livros, capítulos e texto)
 *    O que faz: nomes, pastas e total de capítulos vêm de
 *    bk_livro_nome/pasta/capitulos(0..65), com 0..38 = Antigo Testamento e
 *    39..65 = Novo Testamento. O texto de cada verso ou subtítulo vem de
 *    bk_verso() (limpa o Markdown e atualiza a ortografia).
 *    Por quê: as tabelas e o motor de texto antigos deste arquivo foram
 *    substituídos pelo kernel, que é o conjunto de regras revisado e o mesmo
 *    em todas as versões (conferido nos 31.104 versículos).
 *    Data: 28/11/2026.
 *    Fonte: kernel/ (biblia_kernel.h e biblia_kernel.c), gerado a partir do
 *    motor.biblia.c de origem; veja kernel/LEIAME.md.
 * ----------------------------------------------------------------------------- */

/* -----------------------------------------------------------------------------
 * 2. UTILITÁRIOS DE INTERFACE, CENTRALIZAÇÃO E ENTRADA
 *    O que faz: lê números com segurança, mede o terminal, centraliza linhas,
 *    desenha separadores, mostra data/hora e a grade de livros.
 *    Por quê: a largura da página acompanha a tela (retrato ou paisagem).
 *    Data: mantido sem mudanças na conversão para o kernel em 28/11/2026.
 *    Fonte: motor.biblia.c original deste repositório.
 * ----------------------------------------------------------------------------- */

void limpar_buffer_entrada(void) {
 int c;
 while ((c = getchar()) != '\n' && c != EOF);
}

/* Lê uma linha do teclado e percebe o giro da tela (28/11/2026).
 * Retorna: 1 = linha lida | 0 = tela redimensionada (redesenhar e ler de novo)
 *          -1 = EOF / entrada fechada.
 * Por quê: sem SA_RESTART, o SIGWINCH interrompe o fgets com EINTR; aqui a
 * flag é limpa e quem chamou redesenha a tela atual antes de esperar de novo.
 * A flag também é vista antes de ler, caso o giro ocorra durante o desenho. */
int ler_linha_entrada(char *buf, int tam) {
 for (;;) {
 if (redesenhar_tela) {
 redesenhar_tela = 0;
 return 0;
 }
 errno = 0;
 if (fgets(buf, tam, stdin) != NULL) {
 return 1;
 }
 if (errno == EINTR && !feof(stdin)) {
 clearerr(stdin); /* leitura interrompida pelo sinal: tenta de novo */
 continue;
 }
 return -1;
 }
}

/* Lê um número inteiro de forma segura no Termux (evita loop em EOF e limpa o \n).
 * Retorna: 1 = número lido | 0 = texto ou só ENTER | -1 = EOF
 *          2 = tela redimensionada (quem chamou redesenha e lê de novo). */
int ler_inteiro_seguro(int *destino) {
 char linha[64];
 int st = ler_linha_entrada(linha, sizeof(linha));
 if (st == 0) {
 return 2; /* tela girou: redesenhar */
 }
 if (st < 0) {
 return -1; /* EOF / entrada fechada */
 }
 char *fim;
 long val = strtol(linha, &fim, 10);
 if (fim == linha) {
 return 0; /* Usuário digitou texto ou apenas ENTER */
 }
 *destino = (int)val;
 return 1;
}

void obter_dimensoes_terminal(int *largura, int *altura) {
 struct winsize w;
 if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0 && w.ws_col > 0 && w.ws_row > 0) {
 *largura = w.ws_col;
 *altura = w.ws_row;
 } else {
 *largura = 80;
 *altura = 24;
 }
}

int obter_largura_pagina(void) {
  int cols = 80, rows = 24;
  obter_dimensoes_terminal(&cols, &rows);
  int larg = cols - 4;
  if (larg > LARGURA_PAGINA_MAX) larg = LARGURA_PAGINA_MAX;
  if (larg < 32) larg = 32;
  return larg;
}

int calcular_margem_esquerda(int largura_conteudo) {
 int cols = 80, rows = 24;
 obter_dimensoes_terminal(&cols, &rows);
 if (cols <= largura_conteudo) return 2;
 return (cols - largura_conteudo) / 2;
}

void imprimir_espacos(int qtd) {
 for (int i = 0; i < qtd; i++) {
 putchar(' ');
 }
}

int comprimento_visivel_utf8(const char *texto) {
 int visivel = 0;
 for (int i = 0; texto[i] != '\0'; i++) {
 if ((texto[i] & 0xC0) != 0x80) {
 visivel++;
 }
 }
 return visivel;
}

void imprimir_linha_centralizada(const char *texto, int largura_pagina) {
 int visivel = comprimento_visivel_utf8(texto);
 int margem = calcular_margem_esquerda(largura_pagina);
 int recuo_interno = (largura_pagina > visivel) ? (largura_pagina - visivel) / 2 : 0;
 imprimir_espacos(margem + recuo_interno);
 printf("%s\n", texto);
}

void imprimir_separador(int largura_pagina, char simbolo) {
 int margem = calcular_margem_esquerda(largura_pagina);
 imprimir_espacos(margem);
 printf("%s", COR_BORDA);
 for (int i = 0; i < largura_pagina; i++) {
 putchar(simbolo);
 }
 printf("%s\n", COR_RESET);
}

/* -----------------------------------------------------------------------------
 * 2b. AJUSTE DE TEXTO À LARGURA DA TELA (tela estreita / retrato)
 *    O que faz: antes de imprimir uma linha fixa (menu, cabeçalho, pedido,
 *    pausa), vê se ela cabe nas colunas atuais do terminal, já contando a
 *    margem e o espaço do cursor. Se não cabe, usa a versão curta da linha
 *    (com '\n' nos pontos de quebra preferidos). Uma parte que ainda não
 *    cabe é dividida nos separadores "  |  " e, por fim, entre palavras.
 *    Nunca corta no meio de uma palavra ou de um item como "[0] Voltar:".
 *    As funções devolvem quantas linhas usaram, para a contagem de linhas
 *    da página continuar certa (a página não passa da altura da tela).
 *    Por quê: no teste do dono num celular Moto (Termux em retrato, cerca de
 *    56-58 colunas), a pausa da página quebrava em "[0" / "] Voltar:" e a dica
 *    do zoom era cortada na borda direita. A largura é medida em caracteres
 *    UTF-8 (comprimento_visivel_utf8), não em bytes.
 *    Data: 28/11/2026.
 *    Fonte: teste do dono no celular real + revisão das linhas fixas deste
 *    arquivo a 40, 56 e 80 colunas (28/11/2026).
 * ----------------------------------------------------------------------------- */

#define AJUSTE_MAX_LINHAS 24
#define AJUSTE_MAX_BYTES 512
#define AJUSTE_SEPARADOR "  |  "

typedef struct {
 char linha[AJUSTE_MAX_LINHAS][AJUSTE_MAX_BYTES];
 int total;
} linhas_ajustadas;

int colunas_terminal(void) {
 int cols = 80, rows = 24;
 obter_dimensoes_terminal(&cols, &rows);
 return cols;
}

/* Acrescenta 'n' bytes de 'txt' à linha atual (sem passar do buffer). */
static void ajuste_anexar(linhas_ajustadas *out, const char *txt, size_t n) {
 if (out->total <= 0) return;
 char *dst = out->linha[out->total - 1];
 size_t usado = strlen(dst);
 if (usado + n >= AJUSTE_MAX_BYTES) n = AJUSTE_MAX_BYTES - 1 - usado;
 memcpy(dst + usado, txt, n);
 dst[usado + n] = '\0';
}

static void ajuste_nova_linha(linhas_ajustadas *out) {
 if (out->total < AJUSTE_MAX_LINHAS) {
 out->linha[out->total][0] = '\0';
 out->total++;
 }
}

/* Largura visível (UTF-8) de 'n' bytes. */
static int largura_trecho(const char *s, size_t n) {
 int v = 0;
 for (size_t i = 0; i < n; i++) {
 if ((s[i] & 0xC0) != 0x80) v++;
 }
 return v;
}

/* Quebra um trecho entre palavras. 'col' é a largura já usada na linha
 * atual; 'reserva' vale só para a última linha (cursor do pedido). */
static void ajuste_por_palavras(linhas_ajustadas *out, const char *s, size_t n,
 int largura, int reserva, int *col) {
 size_t i = 0;
 while (i < n) {
 while (i < n && s[i] == ' ') i++;
 if (i >= n) break;
 size_t ini = i;
 while (i < n && s[i] != ' ') i++;
 int lp = largura_trecho(s + ini, i - ini);
 size_t j = i;
 while (j < n && s[j] == ' ') j++;
 int extra = (j >= n) ? reserva : 0; /* última palavra: guarda o cursor */
 if (*col > 0 && *col + 1 + lp + extra > largura) {
 ajuste_nova_linha(out);
 *col = 0;
 }
 if (*col > 0) {
 ajuste_anexar(out, " ", 1);
 (*col)++;
 }
 ajuste_anexar(out, s + ini, i - ini);
 *col += lp;
 }
}

/* Monta as linhas de 'texto' para caber em 'largura' colunas:
 * 1) '\n' = quebra obrigatória (versão curta já dividida);
 * 2) dentro de uma parte, junta os itens separados por "  |  " enquanto
 *    couberem; o separador nunca fica no fim nem no começo de uma linha;
 * 3) item maior que a largura: quebra entre palavras. */
static void montar_linhas_ajustadas(const char *texto, int largura, int reserva,
 linhas_ajustadas *out) {
 out->total = 0;
 const char *parte = texto;
 for (;;) {
 const char *fim_parte = strchr(parte, '\n');
 if (!fim_parte) fim_parte = parte + strlen(parte);
 int ultima_parte = (*fim_parte == '\0');
 ajuste_nova_linha(out);
 int col = 0;
 const char *item = parte;
 const size_t tam_sep = strlen(AJUSTE_SEPARADOR);
 while (item < fim_parte) {
 const char *fim_item = strstr(item, AJUSTE_SEPARADOR);
 if (!fim_item || fim_item > fim_parte) fim_item = fim_parte;
 int ultimo_item = ultima_parte && (fim_item == fim_parte);
 int li = largura_trecho(item, (size_t)(fim_item - item));
 int extra = ultimo_item ? reserva : 0;
 if (col > 0 && col + (int)tam_sep + li + extra <= largura) {
 ajuste_anexar(out, AJUSTE_SEPARADOR, tam_sep);
 ajuste_anexar(out, item, (size_t)(fim_item - item));
 col += (int)tam_sep + li;
 } else {
 if (col > 0) {
 ajuste_nova_linha(out);
 col = 0;
 }
 if (li + extra <= largura) {
 ajuste_anexar(out, item, (size_t)(fim_item - item));
 col = li;
 } else {
 ajuste_por_palavras(out, item, (size_t)(fim_item - item),
 largura, extra, &col);
 }
 }
 item = (fim_item < fim_parte) ? fim_item + tam_sep : fim_parte;
 }
 if (ultima_parte) break;
 parte = fim_parte + 1;
 }
}

/* Imprime texto alinhado à esquerda na coluna 'margem'.
 * longo: versão normal (usada se couber inteira numa linha);
 * curto: versão para tela estreita ('\n' = quebra preferida); NULL = a longa;
 * reserva: colunas guardadas no fim da última linha (cursor de um pedido);
 * nl_final: 1 = termina com '\n'; 0 = cursor fica no fim da última linha;
 * imprimir: 0 = só conta as linhas (usado na conta da altura da página).
 * Retorna o número de linhas usadas. */
int imprimir_ajustado(int margem, const char *longo, const char *curto,
 int reserva, int nl_final, int imprimir) {
 int largura = colunas_terminal() - margem;
 if (largura < 10) largura = 10;
 linhas_ajustadas L;
 if (comprimento_visivel_utf8(longo) + reserva <= largura) {
 L.total = 1;
 snprintf(L.linha[0], AJUSTE_MAX_BYTES, "%s", longo);
 } else {
 montar_linhas_ajustadas(curto ? curto : longo, largura, reserva, &L);
 }
 if (imprimir) {
 for (int i = 0; i < L.total; i++) {
 imprimir_espacos(margem);
 printf("%s", L.linha[i]);
 if (i + 1 < L.total || nl_final) putchar('\n');
 }
 }
 return L.total;
}

/* Imprime texto centralizado na página, com a mesma regra de versão curta.
 * Cabe se não passar da largura da página nem das colunas do terminal. */
int imprimir_centralizada_ajustada(const char *longo, const char *curto) {
 int largura = LARGURA_PAGINA;
 int livre = colunas_terminal() - calcular_margem_esquerda(largura);
 if (livre < largura) largura = (livre < 10) ? 10 : livre;
 linhas_ajustadas L;
 if (comprimento_visivel_utf8(longo) <= largura) {
 L.total = 1;
 snprintf(L.linha[0], AJUSTE_MAX_BYTES, "%s", longo);
 } else {
 montar_linhas_ajustadas(curto ? curto : longo, largura, 0, &L);
 }
 for (int i = 0; i < L.total; i++) {
 imprimir_linha_centralizada(L.linha[i], LARGURA_PAGINA);
 }
 return L.total;
}

/* Mostra "[Pressione ENTER...]" e espera. Retorna 0 se a tela girou antes do
 * ENTER (o fim do capítulo usa isso para redesenhar a última página).
 * 28/11/2026: em tela estreita (menos de ~43 colunas) usa "[ENTER] Voltar
 * ao menu", para o pedido não quebrar na borda. */
int pausar_tela_ou_redimensionar(void) {
 int margem = calcular_margem_esquerda(LARGURA_PAGINA);
 printf("\n%s", COR_DIM);
 imprimir_ajustado(margem, "[Pressione ENTER para voltar ao menu...]",
 "[ENTER] Voltar ao menu", 1, 0, 1);
 printf("%s", COR_RESET);
 fflush(stdout);
 char tmp[32];
 return ler_linha_entrada(tmp, sizeof(tmp));
}

/* Pausa simples (mensagens de opção inválida): se a tela girar, continua
 * esperando o ENTER; o menu seguinte já sai na nova largura. */
void pausar_tela(void) {
 char tmp[32];
 if (pausar_tela_ou_redimensionar() != 0) {
 return;
 }
 while (ler_linha_entrada(tmp, sizeof(tmp)) == 0) {
 /* outro giro: segue esperando */
 }
}

void exibir_data_hora(void) {
 time_t t = time(NULL);
 struct tm tm = *localtime(&t);

 const char *dias_semana[] = {
 "Domingo", "Segunda-feira", "Terça-feira", "Quarta-feira",
 "Quinta-feira", "Sexta-feira", "Sábado"
 };
 const char *meses[] = {
 "Jan", "Fev", "Mar", "Abr", "Mai", "Jun",
 "Jul", "Ago", "Set", "Out", "Nov", "Dez"
 };

 char cabecalho[128];
 snprintf(cabecalho, sizeof(cabecalho), "%s, %02d de %s de %d  |  %02d:%02d",
 dias_semana[tm.tm_wday],
 tm.tm_mday,
 meses[tm.tm_mon],
 tm.tm_year + 1900,
 tm.tm_hour,
 tm.tm_min);

 /* 28/11/2026: em tela estreita a data e a hora ficam em duas linhas
  * (a linha inteira tem até 42 colunas e não cabia em 40). */
 char data_e_hora[128];
 snprintf(data_e_hora, sizeof(data_e_hora), "%s, %02d de %s de %d\n%02d:%02d",
 dias_semana[tm.tm_wday],
 tm.tm_mday,
 meses[tm.tm_mon],
 tm.tm_year + 1900,
 tm.tm_hour,
 tm.tm_min);

 printf("%s", COR_DIM);
 imprimir_centralizada_ajustada(cabecalho, data_e_hora);
 printf("%s", COR_RESET);
}

/* Um livro da grade: " NN - Nome". 28/11/2026: só completa com espaços até
 * 20 colunas quando vem outra coluna depois ('preencher' = 1); antes, o
 * preenchimento da última coluna passava da borda (81 de 80 colunas) e
 * gerava uma linha extra. */
void imprimir_coluna(int numero, const char *texto, int preencher) {
 int tamanho_visivel = comprimento_visivel_utf8(texto);

 printf(" %2d - %s", numero, texto);

 if (!preencher) return;
 int espacos = 20 - tamanho_visivel;
 for (int j = 0; j < espacos; j++) {
 printf(" ");
 }
}

/* Largura real da grade com 'ncols' colunas (26 por coluna, a última sem
 * preenchimento): escolhe o número de colunas que cabe na tela (28/11/2026). */
int largura_grade_livros(int base, int total_livros, int ncols) {
 int maior = 0;
 for (int i = 0; i < total_livros; i++) {
 int pos = i % ncols;
 int w = pos * 26 + 6 + comprimento_visivel_utf8(bk_livro_nome(base + i));
 if (w > maior) maior = w;
 }
 return maior;
}


/* -----------------------------------------------------------------------------
 * 3. LEITURA E EXIBIÇÃO DE CAPÍTULOS (.md) ESTILO PÁGINA CENTRALIZADA
 *    O que faz: abre o capítulo (NN.md ou NNN.md), pagina pela altura da tela
 *    ([ENTER], [T] capítulo inteiro, [0] voltar) e quebra os versos por
 *    palavra na largura da página.
 *    Por quê: leitura confortável em qualquer posição do celular.
 *    Data: 28/11/2026 - o texto de cada linha passa pelo kernel (bk_verso);
 *    se o kernel recusar a linha (erro), ela é ignorada. Também em
 *    28/11/2026: ao girar a tela, a página atual é redesenhada na hora.
 *    Fonte: motor.biblia.c original deste repositório + kernel/ (bk_verso).
 * ----------------------------------------------------------------------------- */

FILE *abrir_arquivo_capitulo(const char *pasta_livro, int capitulo, char *caminho_out) {
 sprintf(caminho_out, "%s/%02d.md", pasta_livro, capitulo);
 FILE *f = fopen(caminho_out, "r");

 if (f == NULL) {
 sprintf(caminho_out, "%s/%03d.md", pasta_livro, capitulo);
 f = fopen(caminho_out, "r");
 }
 return f;
}

/* Retorna: 1 = continuar | 0 = voltar ('0') | 2 = reimprimir capítulo inteiro ('T')
 *          3 = tela girou: redesenhar a página atual | 4 = ENTER: próxima página
 * (28/11/2026: o cabeçalho da nova página passou a ser desenhado em
 * ler_capitulo, que guarda onde cada página começa para poder redesenhá-la.) */
int verificar_pausa_pagina(int *linhas_na_pagina, int *modo_continuo) {
 if (*modo_continuo) return 1;

 int cols = 80, rows = 24;
 obter_dimensoes_terminal(&cols, &rows);
 int limite_linhas = (rows > 8) ? (rows - 5) : 18;

 /* Pausa da página (28/11/2026): a linha inteira tem 68 colunas. Se não
  * cabe (celular em retrato), usa "[T] Capítulo inteiro" e divide nos '|':
  * "[ENTER] Próxima página  |  [T] Capítulo inteiro" / "[0] Voltar:"
  * (ou três linhas em ~40 colunas). O cursor fica no fim da última linha.
  * Cada linha a mais da pausa é tirada do limite, para a página não passar
  * da altura da tela. */
 const char *pausa_longa =
 "[ENTER] Próxima página  |  [T] Ler capítulo inteiro  |  [0] Voltar:";
 const char *pausa_curta =
 "[ENTER] Próxima página  |  [T] Capítulo inteiro  |  [0] Voltar:";
 int margem = calcular_margem_esquerda(LARGURA_PAGINA);
 int linhas_pausa = imprimir_ajustado(margem, pausa_longa, pausa_curta, 2, 0, 0);
 limite_linhas -= (linhas_pausa - 1);

 if (*linhas_na_pagina >= limite_linhas) {
 imprimir_separador(LARGURA_PAGINA, '-');
 printf("%s", COR_DIM);
 imprimir_ajustado(margem, pausa_longa, pausa_curta, 2, 0, 1);
 printf(" %s", COR_RESET);
 fflush(stdout);

 char resp[32];
 int st = ler_linha_entrada(resp, sizeof(resp));
 if (st == 0) {
 return 3; /* tela girou: redesenhar esta página na nova largura */
 }
 if (st < 0) {
 return 0;
 }
 if (resp[0] == '0') {
 return 0;
 }
 if (resp[0] == 't' || resp[0] == 'T') {
 *modo_continuo = 1;
 return 2;
 }
 return 4; /* ENTER: ler_capitulo limpa a tela e abre a próxima página */
 }
 return 1;
}

void imprimir_verso_formatado(const char *versiculo_num, const char *texto, int *linhas_impressas) {
 int margem = calcular_margem_esquerda(LARGURA_PAGINA);
 char prefixo[32];
 snprintf(prefixo, sizeof(prefixo), "[%s] ", versiculo_num);
 int larg_prefixo = comprimento_visivel_utf8(prefixo);

 imprimir_espacos(margem);
 printf("%s%s%s", COR_VERSO, prefixo, COR_RESET);

 int col_atual = larg_prefixo;
 const char *p = texto;

 while (*p != '\0') {
 while (*p == ' ') p++;
 if (*p == '\0') break;

 const char *fim_palavra = p;
 int larg_palavra = 0;
 while (*fim_palavra != '\0' && *fim_palavra != ' ') {
 if ((*fim_palavra & 0xC0) != 0x80) {
 larg_palavra++;
 }
 fim_palavra++;
 }

 if (col_atual > larg_prefixo && (col_atual + 1 + larg_palavra) > LARGURA_PAGINA) {
 putchar('\n');
 (*linhas_impressas)++;
 imprimir_espacos(margem + larg_prefixo);
 col_atual = larg_prefixo;
 } else if (col_atual > larg_prefixo) {
 putchar(' ');
 col_atual++;
 }

 fwrite(p, 1, (size_t)(fim_palavra - p), stdout);
 col_atual += larg_palavra;
 p = fim_palavra;
 }

 printf("\n\n");
 (*linhas_impressas) += 2;
}

void imprimir_subtitulo_formatado(const char *texto, int *linhas_impressas) {
 /* 28/11/2026: o subtítulo longo é quebrado entre palavras na largura da
  * tela (antes passava da borda) e cada linha a mais entra na contagem. */
 int margem = calcular_margem_esquerda(LARGURA_PAGINA);
 char subtitulo[AJUSTE_MAX_BYTES];
 snprintf(subtitulo, sizeof(subtitulo), "(%s)", texto);
 printf("%s%s", COR_TITULO, COR_ITALICO);
 int n = imprimir_ajustado(margem, subtitulo, NULL, 0, 0, 1);
 printf("%s\n\n", COR_RESET);
 (*linhas_impressas) += n + 1;
}

/* Retorna 1 se o arquivo não foi encontrado (main pede ENTER), ou 0 nos demais
 * casos: o usuário apertou '0' ou leu até o fim (o ENTER final agora é pedido
 * aqui, para que o giro da tela nesse momento redesenhe a última página). */
int ler_capitulo(const char *nome_livro, const char *pasta_livro, int capitulo) {
 char caminho_ficheiro[200];
 FILE *ficheiro = abrir_arquivo_capitulo(pasta_livro, capitulo, caminho_ficheiro);

 if (ficheiro == NULL) {
 int margem = calcular_margem_esquerda(LARGURA_PAGINA);
 char erro[300];
 snprintf(erro, sizeof(erro), "(Erro: Não foi possível encontrar o arquivo '%s'.)", caminho_ficheiro);
 printf("\n");
 imprimir_ajustado(margem, erro, NULL, 0, 1, 1); /* quebra entre palavras (28/11/2026) */
 return 1;
 }

 int modo_continuo = 0;
 /* Redesenho ao girar a tela (28/11/2026): guarda onde a página atual começa
  * no arquivo; ao girar, volta para lá e desenha a mesma página de novo. */
 long inicio_pagina = 0;
 int continuacao = 0;

reiniciar_leitura:
 fseek(ficheiro, inicio_pagina, SEEK_SET);
 system("clear");

 char cabecalho[160];
 snprintf(cabecalho, sizeof(cabecalho),
 continuacao ? "%s — Capítulo %d (continuação)" : "%s — Capítulo %d",
 nome_livro, capitulo);
 /* Tela estreita (28/11/2026): "(continuação)" vai para a linha de baixo
  * (ex.: "1 Tessalonicenses — Capítulo 5 (continuação)" tem 44 colunas). */
 char cabecalho_curto[160];
 snprintf(cabecalho_curto, sizeof(cabecalho_curto),
 continuacao ? "%s — Capítulo %d\n(continuação)" : "%s —\nCapítulo %d",
 nome_livro, capitulo);

 imprimir_separador(LARGURA_PAGINA, '=');
 printf("%s", COR_TITULO);
 int linhas_cabecalho = imprimir_centralizada_ajustada(cabecalho, cabecalho_curto);
 printf("%s", COR_RESET);
 imprimir_separador(LARGURA_PAGINA, '=');
 printf("\n");

 char linha[MAX_LINHA];
 char texto_limpo[MAX_LINHA];
 /* separadores + linha vazia + linhas do título (que podem ser duas) */
 int linhas_na_pagina = 3 + linhas_cabecalho;
 long pos_linha = ftell(ficheiro); /* início da linha que vai ser lida */

 for (; fgets(linha, sizeof(linha), ficheiro) != NULL; pos_linha = ftell(ficheiro)) {
 if (strncmp(linha, "---", 3) == 0) {
 break;
 }

 if (linha[0] == '#' || linha[0] == '[') {
 continue;
 }

 int idx = 0;
 while (linha[idx] == '*' || linha[idx] == ' ') {
 idx++;
 }

 /* Verso (número) ou subtítulo (**texto**): antes de imprimir, vê se a
  * página encheu e trata a resposta do usuário (28/11/2026: um só lugar
  * para as duas linhas, com o redesenho ao girar a tela). */
 int eh_verso = (linha[idx] >= '1' && linha[idx] <= '9');
 int eh_subtitulo = !eh_verso && strncmp(linha, "**", 2) == 0 &&
 linha[idx] != '\0' && linha[idx] != '\n';
 if (eh_verso || eh_subtitulo) {
 int acao = verificar_pausa_pagina(&linhas_na_pagina, &modo_continuo);
 if (acao == 0) {
 fclose(ficheiro);
 return 0;
 }
 if (acao == 2) { /* [T]: capítulo inteiro desde o início */
 inicio_pagina = 0;
 continuacao = 0;
 goto reiniciar_leitura;
 }
 if (acao == 4) { /* ENTER: a próxima página começa nesta linha */
 inicio_pagina = pos_linha;
 continuacao = 1;
 goto reiniciar_leitura;
 }
 if (acao == 3) { /* tela girou: redesenha a página atual */
 goto reiniciar_leitura;
 }
 }

 if (eh_verso) {
 char versiculo_num[20];
 int v_pos = 0;

 while (linha[idx] >= '0' && linha[idx] <= '9' && v_pos < 19) {
 versiculo_num[v_pos++] = linha[idx++];
 }
 versiculo_num[v_pos] = '\0';

 while (linha[idx] == '*' || linha[idx] == ' ') {
 idx++;
 }

 /* Kernel: limpa o Markdown e atualiza a ortografia (linha longa demais fica de fora) */
 if (bk_verso(&linha[idx], texto_limpo, sizeof(texto_limpo)) < 0) continue;
 imprimir_verso_formatado(versiculo_num, texto_limpo, &linhas_na_pagina);
 }
 else if (eh_subtitulo) {
 /* Kernel: limpa o Markdown e atualiza a ortografia (linha longa demais fica de fora) */
 if (bk_verso(&linha[idx], texto_limpo, sizeof(texto_limpo)) < 0) continue;
 imprimir_subtitulo_formatado(texto_limpo, &linhas_na_pagina);
 }
 }

 imprimir_separador(LARGURA_PAGINA, '=');
 /* Fim do capítulo: espera o ENTER; se a tela girar, redesenha a última
  * página (ou o capítulo inteiro, no modo [T]) na nova largura. */
 if (pausar_tela_ou_redimensionar() == 0) {
 goto reiniciar_leitura;
 }
 fclose(ficheiro);
 return 0;
}

/* -----------------------------------------------------------------------------
 * 4. FUNÇÃO PRINCIPAL: main
 *    O que faz: registra o SIGWINCH, mostra o cabeçalho e o menu, a lista de
 *    livros e pede o capítulo. Livros vêm do kernel: base 0 = Antigo
 *    Testamento (39 livros), base 39 = Novo Testamento (27 livros).
 *    O menu mostra a linha de doação espontânea via PIX; em tela estreita
 *    (retrato) ela é dividida em duas linhas para não quebrar no meio.
 *    Ao girar a tela (SIGWINCH), o menu, a lista de livros e o pedido do
 *    capítulo são redesenhados na hora, na nova largura.
 *    28/11/2026: título, linha da atualização, dica do zoom, pedido do
 *    capítulo e avisos usam a seção 2b (versão curta ou duas linhas quando
 *    não cabem na tela), e a grade de livros perde uma coluna se não couber.
 *    Por quê: uma única fonte para nomes, pastas e capítulos (o kernel).
 *    Data: 28/11/2026.
 *    Fonte: motor.biblia.c original deste repositório + kernel/.
 * ----------------------------------------------------------------------------- */

/* Desenha a lista de livros (AT ou NT) e o pedido "Escolha um livro".
 * Separado do main em 28/11/2026 para ser redesenhado quando a tela gira. */
void desenhar_lista_livros(int opcao_principal, int base, int total_livros) {
 int margem = calcular_margem_esquerda(LARGURA_PAGINA);

 system("clear");
 imprimir_separador(LARGURA_PAGINA, '=');
 printf("%s", COR_TITULO);
 imprimir_linha_centralizada((opcao_principal == 1) ? "ANTIGO TESTAMENTO" : "NOVO TESTAMENTO", LARGURA_PAGINA);
 printf("%s", COR_RESET);
 imprimir_separador(LARGURA_PAGINA, '=');
 printf("\n");

 int cols_grade = (LARGURA_PAGINA >= 72) ? 3 : ((LARGURA_PAGINA >= 46) ? 2 : 1);
 /* 28/11/2026: confere a largura real da grade; se não cabe com a margem,
  * usa uma coluna a menos (nenhum nome fica cortado na borda). */
 while (cols_grade > 1 &&
        margem + largura_grade_livros(base, total_livros, cols_grade) > colunas_terminal()) {
   cols_grade--;
 }
 for (int i = 0; i < total_livros; i++) {
   if (i % cols_grade == 0) {
     imprimir_espacos(margem);
   }
   int ultima_da_linha = ((i + 1) % cols_grade == 0) || (i + 1 == total_livros);
   imprimir_coluna(i + 1, bk_livro_nome(base + i), !ultima_da_linha);
   if ((i + 1) % cols_grade == 0) {
     printf("\n");
   }
 }

 if (total_livros % cols_grade != 0) {
   printf("\n");
 }

 printf("\n");
 imprimir_espacos(margem); printf(" 0 - Voltar\n");
 imprimir_espacos(margem); printf(" Escolha um livro: ");
 fflush(stdout);
}

int main(void) {
    // REGISTRA O MANIPULADOR DE SINAL PARA REDIMENSIONAMENTO (SIGWINCH)
    struct sigaction sa_winch;
    memset(&sa_winch, 0, sizeof(sa_winch));
    sa_winch.sa_handler = sigwinch_handler;
    sigemptyset(&sa_winch.sa_mask);
    // Sem SA_RESTART (28/11/2026): o sinal interrompe a leitura do teclado
    // (EINTR) para que a tela atual seja redesenhada na hora; veja a seção 0
    sa_winch.sa_flags = 0;
    if (sigaction(SIGWINCH, &sa_winch, NULL) == -1) {
        perror("Erro ao registrar SIGWINCH");
    }
    // Inicializa as variaveis globais de tamanho (para seguranca)
    struct winsize w;
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &w);
    LARGURA_PAGINA_ATUAL = w.ws_col - 2; // -2 para margem
    LINHAS_POR_PAGINA_ATUAL = w.ws_row - 4; // -4 para cabecalho/rodape


 int opcao_principal = 0;
 int opcao_livro = 0;
 int opcao_capitulo = 0;

 do {
 system("clear");
 exibir_data_hora();

 int margem = calcular_margem_esquerda(LARGURA_PAGINA);

 imprimir_separador(LARGURA_PAGINA, '=');
 printf("%s", COR_TITULO);
 /* Tela estreita (28/11/2026): título (54 colunas) e linha da atualização
  * (57 colunas) passam a duas linhas quando não cabem na página. */
 imprimir_centralizada_ajustada("BÍBLIA DIGITAL ALMEIDA 1911 EM PT-BR (DOMÍNIO PÚBLICO)",
 "BÍBLIA DIGITAL ALMEIDA 1911\nEM PT-BR (DOMÍNIO PÚBLICO)");
 imprimir_centralizada_ajustada("Atualização Ortográfica e Gramatical realizada em 11/2026",
 "Atualização Ortográfica e Gramatical\nrealizada em 11/2026");
 printf("%s%s", COR_RESET, COR_DIM);
 imprimir_linha_centralizada("Motor C (ARM64) — Termux", LARGURA_PAGINA);
 imprimir_linha_centralizada("Autor: Romulo CSR", LARGURA_PAGINA);
 imprimir_centralizada_ajustada("Download free: github.com/RomuloCSR",
 "Download free:\ngithub.com/RomuloCSR");
 if (LARGURA_PAGINA >= 50) {
   imprimir_linha_centralizada("Doação espontânea para a obra via PIX: 21980934118", LARGURA_PAGINA);
 } else {
   /* Tela estreita (retrato): divide a linha para não quebrar no meio */
   imprimir_linha_centralizada("Doação espontânea para a obra", LARGURA_PAGINA);
   imprimir_linha_centralizada("via PIX: 21980934118", LARGURA_PAGINA);
 }
 printf("%s", COR_RESET);
 imprimir_separador(LARGURA_PAGINA, '=');
 printf("\n");

 imprimir_espacos(margem + 4); printf("1 - Antigo Testamento\n");
 imprimir_espacos(margem + 4); printf("2 - Novo Testamento\n");
 imprimir_espacos(margem + 4); printf("3 - Sair\n\n");
 /* Dica do zoom (28/11/2026): a linha inteira tem 54 colunas e era cortada
  * na borda do celular em retrato; em tela estreita usa a versão curta. */
 printf("%s", COR_DIM);
 imprimir_ajustado(margem + 4, "Zoom da fonte: movimento de pinça na tela (dois dedos)",
 "Zoom: pinça com dois dedos na tela", 0, 1, 1);
 printf("%s\n", COR_RESET);
 imprimir_espacos(margem + 4); printf("Escolha uma opção: ");
 fflush(stdout);

 int status_menu = ler_inteiro_seguro(&opcao_principal);
 if (status_menu == -1) {
 break; /* Evita loop infinito caso stdin seja fechado no Termux */
 }
 if (status_menu == 0 || status_menu == 2) { /* 2 = tela girou: redesenha o menu */
 opcao_principal = 0;
 continue;
 }

 if (opcao_principal == 1 || opcao_principal == 2) {
 /* Livros do kernel: AT = 0..38, NT = 39..65 */
 int base = (opcao_principal == 1) ? 0 : 39;
 int total_livros = (opcao_principal == 1) ? 39 : 27;

 desenhar_lista_livros(opcao_principal, base, total_livros);

 int status_livro;
 while ((status_livro = ler_inteiro_seguro(&opcao_livro)) == 2) {
 desenhar_lista_livros(opcao_principal, base, total_livros); /* tela girou */
 }
 if (status_livro == -1) {
 break;
 }
 if (status_livro == 0) {
 continue;
 }
 margem = calcular_margem_esquerda(LARGURA_PAGINA); /* largura pode ter mudado */

 if (opcao_livro >= 1 && opcao_livro <= total_livros) {
 int total_do_livro = bk_livro_capitulos(base + opcao_livro - 1);

 int status_cap;
 for (;;) {
 /* Pedido do capítulo (28/11/2026): até 58 colunas (1 Tessalonicenses);
  * em tela estreita vai em duas linhas, com o cursor no fim da segunda. */
 char pedido[160], pedido_curto[160];
 snprintf(pedido, sizeof(pedido), "%s selecionado. Digite o capítulo (1 a %d):",
 bk_livro_nome(base + opcao_livro - 1), total_do_livro);
 snprintf(pedido_curto, sizeof(pedido_curto), "%s selecionado.\nDigite o capítulo (1 a %d):",
 bk_livro_nome(base + opcao_livro - 1), total_do_livro);
 printf("\n");
 imprimir_ajustado(margem, pedido, pedido_curto, 4, 0, 1);
 printf(" ");
 fflush(stdout);

 status_cap = ler_inteiro_seguro(&opcao_capitulo);
 if (status_cap != 2) {
 break;
 }
 /* Tela girou: redesenha a lista, mostra o livro já escolhido e pede
  * o capítulo de novo na nova largura (28/11/2026). */
 desenhar_lista_livros(opcao_principal, base, total_livros);
 printf("%d\n", opcao_livro);
 margem = calcular_margem_esquerda(LARGURA_PAGINA);
 }
 if (status_cap == -1) {
 break;
 }

 if (status_cap == 1 &&
 opcao_capitulo >= 1 && opcao_capitulo <= total_do_livro) {
 /* Retorna 1 só quando o arquivo não existe; o ENTER do fim do
  * capítulo é pedido dentro de ler_capitulo (28/11/2026). */
 int arquivo_ausente = ler_capitulo(bk_livro_nome(base + opcao_livro - 1), bk_livro_pasta(base + opcao_livro - 1), opcao_capitulo);
 if (arquivo_ausente) {
 pausar_tela();
 }
 } else {
 /* Mensagem de capítulo inválido: em tela estreita, duas linhas
  * (quebra entre palavras se ainda não couber) - 28/11/2026. */
 char aviso[200], aviso_curto[200];
 snprintf(aviso, sizeof(aviso), "Capítulo inválido! O livro de %s possui capítulos de 1 a %d.",
 bk_livro_nome(base + opcao_livro - 1), total_do_livro);
 snprintf(aviso_curto, sizeof(aviso_curto), "Capítulo inválido!\n%s: capítulos de 1 a %d.",
 bk_livro_nome(base + opcao_livro - 1), total_do_livro);
 printf("\n");
 imprimir_ajustado(margem, aviso, aviso_curto, 0, 1, 1);
 pausar_tela();
 }
 } else if (opcao_livro != 0) {
 printf("\n");
 imprimir_espacos(margem);
 printf("Opção de livro inválida!\n");
 pausar_tela();
 }

 } else if (opcao_principal == 3) {
 int margem_saida = calcular_margem_esquerda(LARGURA_PAGINA);
 printf("\n");
 imprimir_espacos(margem_saida);
 printf("Saindo do aplicativo...\n");
 } else {
 int margem_inv = calcular_margem_esquerda(LARGURA_PAGINA);
 printf("\n");
 imprimir_espacos(margem_inv);
 printf("Opção inválida! Tente novamente.\n");
 pausar_tela();
 }

 } while (opcao_principal != 3);

 return 0;
}
