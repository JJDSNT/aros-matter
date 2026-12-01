#include <openssl/rand.h>
#include <openssl/evp.h>
#include <openssl/err.h>
#include <stdio.h>
#include <openssl/crypto.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <dos/dosextens.h>
#include <string.h>
int main(void){ unsigned char b[32]; int i, z = 0, r; setvbuf(stdout, NULL, _IONBF, 0); ((struct Process *)FindTask(NULL))->pr_WindowPtr = (APTR)-1; printf("start\n"); OPENSSL_init_crypto(OPENSSL_INIT_NO_LOAD_CONFIG, NULL); printf("init\n"); memset(b, 0, 32); printf("RAND_status %d\n", RAND_status()); r = RAND_bytes(b, 32); for (i = 0; i < 32; i++) z |= b[i]; printf("RAND_bytes %d written %d\n", r, z != 0); { EVP_PKEY *k = EVP_PKEY_Q_keygen(NULL, NULL, "X25519"); printf("X25519 key %s\n", k ? "made" : "refused"); } { unsigned long e = ERR_get_error(); if (e) printf("first error: %s\n", ERR_reason_error_string(e)); } return 0; }
