#pragma once
/* Mesma ABI Darwin usada pelos codecs e pelo SQLite do mOS. */
#include "../shim-h264/pthread.h"
#define PTHREAD_MUTEX_INITIALIZER {0, {0}}
