/* mOS — a parte C do _DarwinFoundation1 (como no SDK do macOS 15+: errno e math). Os cabeçalhos são os do
 * guarda-chuva Darwin; este módulo clang existe para o overlay Swift _DarwinFoundation1 ter um módulo de base
 * que não seja o Darwin (o Darwin Swift reexporta os _DarwinFoundation, não o contrário). */
#include <errno.h>
#include <math.h>
