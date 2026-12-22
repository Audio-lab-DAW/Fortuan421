/* task PF P7 test helper (for: task H37): prints "<name> <offset> <length>" or "<name> none" for each name, reading the first 1 MB of a file */
#include <stdio.h>
#include <stdlib.h>
#include "pf_zip.h"
int main(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "usage: test_pf_zip file name...\n"); return 2; }
  FILE *f = fopen(argv[1], "rb"); if (!f) { perror("open"); return 2; }
  unsigned char *b = malloc(1 << 20); size_t n = fread(b, 1, 1 << 20, f); fclose(f);
  for (int i = 2; i < argc; i++) { size_t o, l; if (pf_find(b, n, argv[i], &o, &l)) printf("%s %zu %zu\n", argv[i], o, l); else printf("%s none\n", argv[i]); }
  free(b); return 0;
}
