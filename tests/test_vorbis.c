#ifdef TEST_VORBIS
#include <stdio.h>
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
#include <stdlib.h>
#include <sys/stat.h>
#define STB_DS_IMPLEMENTATION
#include "stb_ds.h"
#define STB_DEFINE
#include "mini_stb.h"

#if defined(_MSC_VER) && _MSC_VER >= 1300
#define stat(path, statbuf) _stat(path, statbuf)
#endif

int main(int argc, char **argv)
{
   char **filenames = NULL;
   int chan, samplerate;
   short *output;
   int samples;
   ptrdiff_t i;
   struct stat sb;
   FILE *f;

   if (argc < 2)
       return 1;

   if (stat(argv[1], &sb) == 0 && (sb.st_mode & S_IFMT) == S_IFDIR) {
      filenames = stb_readdir_recursive(argv[1], "*.ogg");
   } else {
      stbds_arrpush(filenames, argv[1]);
   }

   if (stbds_arrlen(filenames) == 0)
      printf("No files.\n");
   else
      for (i=0; i < stbds_arrlen(filenames); ++i) {
         output = NULL;
         printf("%s: ", filenames[i]);
         samples = stb_vorbis_decode_filename(filenames[i], &chan, &samplerate, &output);
         if (samples < 0)
            printf("=== ERROR ===: %d\n", -samples);
         if (output) {
            printf("chan=%d samplerate=%d\n", chan, samplerate);
            if (stbds_arrlen(filenames) == 1) {
               f = fopen("decoded.raw", "wb");
               if (f) {
                  fwrite(output, chan * sizeof(short), samples, f);
                  fclose(f);
               }
               free(output);
            }
         }
   }
   return 0;
}
#endif
