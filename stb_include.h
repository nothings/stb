// stb_include.h - v0.3 - parse and process #include directives - public domain
//
//          SECURITY CONCERNS
//
//          - if you let other people control the inputs to this,
//            they can read arbitrary files from the filesystem.
//
//          - there may be other security bugs too. this isn't meant
//            for untrusted inputs
//
// To build this, in one source file that includes this file do
//      #define STB_INCLUDE_IMPLEMENTATION
//
// This program parses a string and replaces lines of the form
//         #include "foo"
// with the contents of a file named "foo". It also embeds the appropriate
// #line directives. Note that all include files must reside reside in the
// location specified relative to the path passed to the API; it does not
// check multiple directories.
//
// If the string contains a line of the form
//         #inject
// then it will be replaced with the contents of the string 'inject' passed to the API.
//
// Options:
//
//      Define STB_INCLUDE_LINE_GLSL to get GLSL-style #line directives
//      which use numbers instead of filenames.
//
//      Define STB_INCLUDE_LINE_NONE to disable output of #line directives.
//
//      Define STB_INCLUDE_MALLOC, STB_INCLUDE_REALLOC, STB_INCLUDE_FREE to avoid using malloc,realloc,free
//
//      Define STB_INCLUDE_NO_C_COMMENT_PROCESSING to disable comment processing.
//
// Comments:
//
//      Comments are only handled in a simple way to allow commenting out include/inject:
//
//      #include "foo.h"                  <- included
//      // #include "foo.h"               <- not included
//      /* #include "foo.h" */            <- not included
//      /* foo */   #include "foo.h"      <- NOT INCLUDED!
//      #include /* foo */ "foo.h"        <- NOT INCLUDED!
//
//      This processing can be disabled entirely by defining STB_INCLUDE_NO_C_COMMENT_PROCESSING
//      before the implementation, which causes the first 3 cases to be included.
//
// Standard libraries:
//
//      stdio.h     FILE, fopen, fclose, fseek, ftell
//      stdlib.h    malloc, realloc, free
//      string.h    strcpy, strncmp, memcpy
//
// Credits:
//
// Written by Sean Barrett.
//
// Fixes:
//  Michal Klos
//  AnthoFoxo

#ifndef STB_INCLUDE_STB_INCLUDE_H
#define STB_INCLUDE_STB_INCLUDE_H

#ifdef __cplusplus
extern "C" {
#endif

// Do include-processing on the string 'str'. To free the return value, pass it to stb_include_free()
char *stb_include_string(const char *str, const char *inject, const char *path_to_includes, const char *filename_for_line_directive, char error[256]);

// Concatenate the strings 'strs' and do include-processing on the result. To free the return value, pass it to stb_include_free()
char *stb_include_strings(const char **strs, int count, const char *inject, const char *path_to_includes, const char *filename_for_line_directive, char error[256]);

// Load the file 'filename' and do include-processing on the string therein. note that
// 'filename' is opened directly; 'path_to_includes' is not used. To free the return value, pass it to stb_include_free()
char *stb_include_file(const char *filename, const char *inject, const char *path_to_includes, char error[256]);

// Free return values of stb_include_xxx
void stb_include_free(char *p);

#ifdef __cplusplus
}
#endif

#endif


#ifdef STB_INCLUDE_IMPLEMENTATION

#ifndef STB_INCLUDE_MALLOC
#define STB_INCLUDE_MALLOC(sz)           malloc(sz)
#define STB_INCLUDE_REALLOC(p,newsz)     realloc(p,newsz)
#define STB_INCLUDE_FREE(p)              free(p)
#endif

#ifdef __cplusplus
#define STBINCDEF extern "C"
#else
#define STBINCDEF
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

STBINCDEF void stb_include_free(char *p)
{
   STB_INCLUDE_FREE(p);
}

static char *stb_include_load_file(char *filename, size_t *plen)
{
   char *text;
   size_t len;
   FILE *f = fopen(filename, "rb");
   if (f == 0) return 0;
   fseek(f, 0, SEEK_END);
   len = (size_t) ftell(f);
   if (plen) *plen = len;
   text = (char *) STB_INCLUDE_MALLOC(len+1);
   if (text == 0) {
      fclose(f);
      return 0;
   }
   fseek(f, 0, SEEK_SET);
   fread(text, 1, len, f);
   fclose(f);
   text[len] = 0;
   return text;
}

typedef struct
{
   int offset;
   int end;
   char *filename;
   int next_line_after;
} include_info;

static include_info *stb_include_append_include(include_info *array, int len, int offset, int end, char *filename, int next_line)
{
   include_info *z = (include_info *) STB_INCLUDE_REALLOC(array, sizeof(*z) * (len+1));
   z[len].offset   = offset;
   z[len].end      = end;
   z[len].filename = filename;
   z[len].next_line_after = next_line;
   return z;
}

static void stb_include_free_includes(include_info *array, int len)
{
   int i;
   for (i=0; i < len; ++i)
      STB_INCLUDE_FREE(array[i].filename);
   STB_INCLUDE_FREE(array);
}

static int stb_include_isspace(int ch)
{
   return (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n');
}

// find location of all #include and #inject
static int stb_include_find_includes(char *text, include_info **plist)
{
   int line_count = 1;
   int inc_count = 0;
   char *s = text, *start;
   include_info *list = NULL;
   while (*s) {
      // parse is always at start of line when we reach here
      start = s;
      while (*s == ' ' || *s == '\t')
         ++s;
      if (*s == '#') {
         ++s;
         while (*s == ' ' || *s == '\t')
            ++s;
         if (0==strncmp(s, "include", 7) && stb_include_isspace(s[7])) {
            s += 7;
            while (*s == ' ' || *s == '\t')
               ++s;
            if (*s == '"') {
               char *t = ++s;
               while (*t != '"' && *t != '\n' && *t != '\r' && *t != 0)
                  ++t;
               if (*t == '"') {
                  char *filename = (char *) STB_INCLUDE_MALLOC(t-s+1);
                  memcpy(filename, s, t-s);
                  filename[t-s] = 0;
                  s=t;
                  while (*s != '\r' && *s != '\n' && *s != 0)
                     ++s;
                  // s points to the newline, so s-start is everything except the newline
                  list = stb_include_append_include(list, inc_count++, start-text, s-text, filename, line_count+1);
               }
            }
         } else if (0==strncmp(s, "inject", 6) && (stb_include_isspace(s[6]) || s[6]==0)) {
            while (*s != '\r' && *s != '\n' && *s != 0)
               ++s;
            list = stb_include_append_include(list, inc_count++, start-text, s-text, NULL, line_count+1);
         }
      }

#ifdef STB_INCLUDE_NO_C_COMMENT_PROCESSING
      while (*s != '\r' && *s != '\n' && *s != 0)
         ++s;
#else
      // scan to end of line, checking for comments
      while (*s != '\r' && *s != '\n' && *s != 0) {
         if (*s == '/') {
            if (s[1] == '/')
               // scan to end of line ignoring contents
               while (*s != '\r' && *s != '\n' && *s != 0)
                  ++s;
            else if (s[1] == '*') {
               // scan for end of comment
               s += 2;
               for(;;) {
                  if (*s == 0) break;
                  if (s[0] == '*' && s[1] == '/') break;
                  ++s;
               }
               if (*s) s += 2;
            }
         } else
            ++s;
      }
#endif

      if (*s == '\r' || *s == '\n') {
         s = s + (s[0] + s[1] == '\r' + '\n' ? 2 : 1);
      }
      ++line_count;
   }
   *plist = list;
   return inc_count;
}

// avoid dependency on sprintf()
static void stb_include_itoa(char str[9], int n)
{
   int i;
   for (i=0; i < 8; ++i)
      str[i] = ' ';
   str[i] = 0;

   for (i=1; i < 8; ++i) {
      str[7-i] = '0' + (n % 10);
      n /= 10;
      if (n == 0)
         break;
   }
}

static char *stb_include_append(char *str, size_t *curlen, char *addstr, size_t addlen)
{
   str = (char *) STB_INCLUDE_REALLOC(str, *curlen + addlen);
   memcpy(str + *curlen, addstr, addlen);
   *curlen += addlen;
   return str;
}

// append src at dst[dst_len], truncating to fit in dst_size bytes including the
// terminating '\0'; returns the new length
static size_t stb_include_strlcat(char *dst, size_t dst_size, size_t dst_len, const char *src)
{
   size_t src_len;
   size_t avail;
   if (dst_size == 0 || dst_len >= dst_size - 1)
      return dst_len;
   src_len = strlen(src);
   avail = dst_size - 1 - dst_len;
   if (src_len > avail)
      src_len = avail;
   memcpy(dst + dst_len, src, src_len);
   dst[dst_len + src_len] = '\0';
   return dst_len + src_len;
}

STBINCDEF char *stb_include_string(const char *cstr, const char *cinject, const char *path_to_includes, const char *filename, char error[256])
{
   char *str = (char *) cstr;
   char *inject = (char *) cinject;
   char temp[4096];
   include_info *inc_list;
   int i, num = stb_include_find_includes(str, &inc_list);
   size_t source_len = strlen(str);
   char *text=0;
   size_t textlen=0, last=0;
   size_t templen;
   for (i=0; i < num; ++i) {
      text = stb_include_append(text, &textlen, str+last, inc_list[i].offset - last);
      // write out line directive for the include
      #ifndef STB_INCLUDE_LINE_NONE
      #ifdef STB_INCLUDE_LINE_GLSL
      if (textlen != 0)  // GLSL #version must appear first, so don't put a #line at the top
      #endif
      {
         stb_include_strlcat(temp, sizeof(temp), 0, "#line ");
         stb_include_itoa(temp+6, 1);
         templen = 6+8; // stb_include_itoa always writes 8 characters
         templen = stb_include_strlcat(temp, sizeof(temp), templen, " ");
         #ifdef STB_INCLUDE_LINE_GLSL
         stb_include_itoa(temp+15, i+1);
         templen = 15+8;
         #else
         templen = stb_include_strlcat(temp, sizeof(temp), templen, "\"");
         if (inc_list[i].filename == 0)
            templen = stb_include_strlcat(temp, sizeof(temp), templen, "INJECT");
         else if (strlen(inc_list[i].filename) < 2048) // leave room for the closing quote and newline
            templen = stb_include_strlcat(temp, sizeof(temp), templen, inc_list[i].filename);
         templen = stb_include_strlcat(temp, sizeof(temp), templen, "\"");
         #endif
         templen = stb_include_strlcat(temp, sizeof(temp), templen, "\n");
         text = stb_include_append(text, &textlen, temp, templen);
      }
      #endif
      if (inc_list[i].filename == 0) {
         if (inject != 0)
            text = stb_include_append(text, &textlen, inject, strlen(inject));
      } else {
         char *inc;
         size_t path_len = path_to_includes ? strlen(path_to_includes) : 0;
         size_t inc_len = strlen(inc_list[i].filename);
         // need path_len + '/' + inc_len + '\0' <= sizeof(temp), written so it can't wrap
         if (path_len >= sizeof(temp) - 1 || inc_len >= sizeof(temp) - 1 - path_len) {
            if (error) {
               size_t errlen = 0;
               error[0] = '\0';
               errlen = stb_include_strlcat(error, 256, errlen, "Error: include path too long '");
               errlen = stb_include_strlcat(error, 256, errlen, inc_list[i].filename);
               stb_include_strlcat(error, 256, errlen, "'");
            }
            stb_include_free_includes(inc_list, num);
            STB_INCLUDE_FREE(text);
            return NULL;
         }
         templen = 0;
         if (path_to_includes) { // if NULL, don't prepend "/", which would mean the filesystem root
            templen = stb_include_strlcat(temp, sizeof(temp), templen, path_to_includes);
            templen = stb_include_strlcat(temp, sizeof(temp), templen, "/");
         }
         stb_include_strlcat(temp, sizeof(temp), templen, inc_list[i].filename);
         inc = stb_include_file(temp, inject, path_to_includes, error);
         if (inc == NULL) {
            stb_include_free_includes(inc_list, num);
            return NULL;
         }
         text = stb_include_append(text, &textlen, inc, strlen(inc));
         STB_INCLUDE_FREE(inc);
      }
      // write out line directive
      #ifndef STB_INCLUDE_LINE_NONE
      stb_include_strlcat(temp, sizeof(temp), 0, "\n#line ");
      stb_include_itoa(temp+6, inc_list[i].next_line_after);
      templen = 6+8;
      templen = stb_include_strlcat(temp, sizeof(temp), templen, " ");
      #ifdef STB_INCLUDE_LINE_GLSL
      stb_include_itoa(temp+15, 0);
      templen = 15+8;
      #else
      if (filename) {
         if (strlen(filename) < 2048)
            templen = stb_include_strlcat(temp, sizeof(temp), templen, filename);
      } else
         templen = stb_include_strlcat(temp, sizeof(temp), templen, "source-file");
      #endif
      text = stb_include_append(text, &textlen, temp, templen);
      // no newlines, because we kept the #include newlines, which will get appended next
      #endif
      last = inc_list[i].end;
   }
   text = stb_include_append(text, &textlen, str+last, source_len - last + 1); // append '\0'
   stb_include_free_includes(inc_list, num);
   return text;
}

STBINCDEF char *stb_include_strings(const char **strs, int count, const char *inject, const char *path_to_includes, const char *filename, char error[256])
{
   char *text;
   char *result;
   int i;
   size_t length=0;
   for (i=0; i < count; ++i)
      length += strlen(strs[i]);
   text = (char *) STB_INCLUDE_MALLOC(length+1);
   length = 0;
   for (i=0; i < count; ++i) {
      strcpy(text + length, strs[i]);
      length += strlen(strs[i]);
   }
   result = stb_include_string(text, inject, path_to_includes, filename, error);
   STB_INCLUDE_FREE(text);
   return result;
}

STBINCDEF char *stb_include_file(const char *cfilename, const char *inject, const char *path_to_includes, char error[256])
{
   char *filename = (char *) cfilename;
   size_t len;
   char *result;
   char *text = filename ? stb_include_load_file(filename, &len) : NULL;
   if (text == NULL) {
      if (error) {
         size_t errlen = 0;
         error[0] = '\0';
         errlen = stb_include_strlcat(error, 256, errlen, "Error: couldn't load '");
         errlen = stb_include_strlcat(error, 256, errlen, filename ? filename : "(null)");
         stb_include_strlcat(error, 256, errlen, "'");
      }
      return 0;
   }
   result = stb_include_string(text, inject, path_to_includes, filename, error);
   STB_INCLUDE_FREE(text);
   return result;
}

#endif // STB_INCLUDE_IMPLEMENTATION
