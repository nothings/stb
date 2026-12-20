#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>

#define STBI_WINDOWS_UTF8

#ifndef _WIN32
#include <strings.h> // POSIX name
#define stricmp(a, b) strcasecmp(a, b)
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_DS_IMPLEMENTATION
#include "stb_ds.h"

#define STB_DEFINE
#include "mini_stb.h"

static unsigned int fnv1a_hash32(const stbi_uc *bytes, size_t len)
{
   unsigned int hash = 0x811c9dc5;
   unsigned int mul = 0x01000193;
   size_t i;

   for (i = 0; i < len; ++i)
      hash = (hash ^ bytes[i]) * mul;

   return hash;
}

static int is_image_ext(const char *ext)
{
   if (!ext) return 0;
   return !stricmp(ext, ".jpg") || !stricmp(ext, ".jpeg") || !stricmp(ext, ".png") ||
      !stricmp(ext, ".bmp") || !stricmp(ext, ".tga") || !stricmp(ext, ".gif") ||
      !stricmp(ext, ".psd") || !stricmp(ext, ".hdr") ||
      !stricmp(ext, ".ppm") || !stricmp(ext, ".pgm");
}

// The idea for this test is to leave <test suite>/ref_results.csv checked in,
// and then you can run this test after making image loader changes. If the
// ref results change (as per git diff), confirm that the change was
// intentional. If so, commit them as well; if not, undo.
int main(int argc, char **argv)
{
   char buffer[256];
   char *suite;
   char **files;
   FILE *csv_file;
   ptrdiff_t i;

   if (argc < 2) {
      fprintf(stderr, "usage: %s <test suite dir>\n", argv[0]);
      return 1;
   }

   suite = argv[1];

   files = stb_readdir_recursive(suite, NULL);
   if (!files) {
      fprintf(stderr, "%s files not found!\n", suite);
      return 1;
   }

   // remove csv files from list
   for (i = 0; i < stbds_arrlen(files); ) {
      const char *ext = strrchr(files[i], '.');
      if (!is_image_ext(ext)) {
         stbds_arrdelswap(files, i);
      } else {
         ++i;
      }
   }
   
   // sort remaining files by name
   qsort(files, stbds_arrlen(files), sizeof(char*), stb_qsort_strcmp(0));

   stb_snprintf(buffer, sizeof(buffer), "%s/ref_results.csv", suite);
   csv_file = fopen(buffer, "w");
   if (!csv_file) {
      fprintf(stderr, "error opening ref results for writing!\n");
      stb_readdir_free(files);
      return 1;
   }

   fprintf(csv_file, "filename,width,height,ncomp,error,hash\n");
   for (i = 0; i < stbds_arrlen(files); ++i) {
      char *filename = files[i];
      int width, height, ncomp;
      stbi_uc *pixels = stbi_load(filename, &width, &height, &ncomp, 0);
      const char *error = "";
      unsigned int hash = 0;

      if (!pixels)
         error = stbi_failure_reason();
      else {
         hash = fnv1a_hash32(pixels, width * height * ncomp);
         stbi_image_free(pixels);
      }

      fprintf(csv_file, "%s,%d,%d,%d,%s,0x%08x\n", filename, width, height, ncomp, error, hash);
   }

   fclose(csv_file);
   stb_readdir_free(files);

   printf("%s: all done!\n", suite);
   return 0;
}
