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
   long file_size;
   size_t len;
   size_t read_len;
   FILE *f = fopen(filename, "rb");
   if (f == 0) return 0;
   if (fseek(f, 0, SEEK_END) != 0) {
      fclose(f);
      return 0;
   }
   file_size = ftell(f);
   if (file_size < 0) {
      fclose(f);
      return 0;
   }
   len = (size_t) file_size;
   if (len == (size_t)-1) {
      fclose(f);
      return 0;
   }
   if (plen) *plen = len;
   text = (char *) STB_INCLUDE_MALLOC(len+1);
   if (text == 0) {
      fclose(f);
      return 0;
   }
   if (fseek(f, 0, SEEK_SET) != 0) {
      STB_INCLUDE_FREE(text);
      fclose(f);
      return 0;
   }
   read_len = fread(text, 1, len, f);
   fclose(f);
   if (read_len != len) {
      STB_INCLUDE_FREE(text);
      return 0;
   }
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

static void stb_include_free_includes(include_info *array, int len)
{
   int i;
   for (i=0; i < len; ++i)
      STB_INCLUDE_FREE(array[i].filename);
   STB_INCLUDE_FREE(array);
}

static include_info *stb_include_append_include(include_info *array, int len, int offset, int end, char *filename, int next_line)
{
   include_info *z;
   if (len < 0 || (size_t)len >= ((size_t)-1) / sizeof(*z)) {
      stb_include_free_includes(array, len > 0 ? len : 0);
      STB_INCLUDE_FREE(filename);
      return NULL;
   }
   z = (include_info *) STB_INCLUDE_REALLOC(array, sizeof(*z) * ((size_t)len + 1));
   if (z == NULL) {
      stb_include_free_includes(array, len);
      STB_INCLUDE_FREE(filename);
      return NULL;
   }
   z[len].offset   = offset;
   z[len].end      = end;
   z[len].filename = filename;
   z[len].next_line_after = next_line;
   return z;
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
                  char *filename = (char *) STB_INCLUDE_MALLOC((size_t)(t-s)+1);
                  if (filename == NULL) {
                     stb_include_free_includes(list, inc_count);
                     *plist = NULL;
                     return -1;
                  }
                  memcpy(filename, s, (size_t)(t-s));
                  filename[t-s] = 0;
                  s=t;
                  while (*s != '\r' && *s != '\n' && *s != 0)
                     ++s;
                  // s points to the newline, so s-start is everything except the newline
                  list = stb_include_append_include(list, inc_count, (int)(start-text), (int)(s-text), filename, line_count+1);
                  if (list == NULL) {
                     *plist = NULL;
                     return -1;
                  }
                  ++inc_count;
               }
            }
         } else if (0==strncmp(s, "inject", 6) && (stb_include_isspace(s[6]) || s[6]==0)) {
            while (*s != '\r' && *s != '\n' && *s != 0)
               ++s;
            list = stb_include_append_include(list, inc_count, (int)(start-text), (int)(s-text), NULL, line_count+1);
            if (list == NULL) {
               *plist = NULL;
               return -1;
            }
            ++inc_count;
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

static void stb_include_out_of_memory(char *error)
{
   if (error) strcpy(error, "Error: out of memory");
}

static char *stb_include_append(char *str, size_t *curlen, char *addstr, size_t addlen)
{
   char *new_str;
   size_t total_len;
   if (*curlen > ((size_t)-1) - addlen) {
      STB_INCLUDE_FREE(str);
      return NULL;
   }
   total_len = *curlen + addlen;
   new_str = (char *) STB_INCLUDE_REALLOC(str, total_len ? total_len : 1);
   if (new_str == NULL) {
      STB_INCLUDE_FREE(str);
      return NULL;
   }
   if (addlen > 0) {
      memcpy(new_str + *curlen, addstr, addlen);
      *curlen = total_len;
   }
   return new_str;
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
   if (num < 0) {
      stb_include_out_of_memory(error);
      return NULL;
   }
   for (i=0; i < num; ++i) {
      text = stb_include_append(text, &textlen, str+last, (size_t)(inc_list[i].offset) - last);
      if (text == NULL) {
         stb_include_out_of_memory(error);
         stb_include_free_includes(inc_list, num);
         return NULL;
      }
      // write out line directive for the include
      #ifndef STB_INCLUDE_LINE_NONE
      #ifdef STB_INCLUDE_LINE_GLSL
      if (textlen != 0)  // GLSL #version must appear first, so don't put a #line at the top
      #endif
      {
         strcpy(temp, "#line ");
         stb_include_itoa(temp+6, 1);
         strcat(temp, " ");
         #ifdef STB_INCLUDE_LINE_GLSL
         stb_include_itoa(temp+15, i+1);
         #else
         strcat(temp, "\"");
         if (inc_list[i].filename == 0)
            strcat(temp, "INJECT");
         else if (strlen(inc_list[i].filename) < 2048)
            strcat(temp, inc_list[i].filename);
         strcat(temp, "\"");
         #endif
         strcat(temp, "\n");
         text = stb_include_append(text, &textlen, temp, strlen(temp));
         if (text == NULL) {
            stb_include_out_of_memory(error);
            stb_include_free_includes(inc_list, num);
            return NULL;
         }
      }
      #endif
      if (inc_list[i].filename == 0) {
         if (inject != 0) {
            text = stb_include_append(text, &textlen, inject, strlen(inject));
            if (text == NULL) {
               stb_include_out_of_memory(error);
               stb_include_free_includes(inc_list, num);
               return NULL;
            }
         }
      } else {
         char *inc;
         strcpy(temp, path_to_includes);
         strcat(temp, "/");
         if (strlen(inc_list[i].filename) < 2048)
            strcat(temp, inc_list[i].filename);
         inc = stb_include_file(temp, inject, path_to_includes, error);
         if (inc == NULL) {
            stb_include_free_includes(inc_list, num);
            STB_INCLUDE_FREE(text);
            return NULL;
         }
         text = stb_include_append(text, &textlen, inc, strlen(inc));
         STB_INCLUDE_FREE(inc);
         if (text == NULL) {
            stb_include_out_of_memory(error);
            stb_include_free_includes(inc_list, num);
            return NULL;
         }
      }
      // write out line directive
      #ifndef STB_INCLUDE_LINE_NONE
      strcpy(temp, "\n#line ");
      stb_include_itoa(temp+6, inc_list[i].next_line_after);
      strcat(temp, " ");
      #ifdef STB_INCLUDE_LINE_GLSL
      stb_include_itoa(temp+15, 0);
      #else
      if (filename) {
         if (strlen(filename) < 2048)
            strcat(temp, filename);
      } else
         strcat(temp, "source-file");
      #endif
      text = stb_include_append(text, &textlen, temp, strlen(temp));
      if (text == NULL) {
         stb_include_out_of_memory(error);
         stb_include_free_includes(inc_list, num);
         return NULL;
      }
      // no newlines, because we kept the #include newlines, which will get appended next
      #endif
      last = (size_t)inc_list[i].end;
   }
   text = stb_include_append(text, &textlen, str+last, source_len - last + 1); // append '\0'
   if (text == NULL)
      stb_include_out_of_memory(error);
   stb_include_free_includes(inc_list, num);
   return text;
}

STBINCDEF char *stb_include_strings(const char **strs, int count, const char *inject, const char *path_to_includes, const char *filename, char error[256])
{
   char *text;
   char *result;
   int i;
   size_t length=0;
   for (i=0; i < count; ++i) {
      size_t slen = strlen(strs[i]);
      if (length > ((size_t)-1) - 1 - slen) {
         stb_include_out_of_memory(error);
         return NULL;
      }
      length += slen;
   }
   text = (char *) STB_INCLUDE_MALLOC(length+1);
   if (text == NULL) {
      stb_include_out_of_memory(error);
      return NULL;
   }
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
   char *text = stb_include_load_file(filename, &len);
   if (text == NULL) {
      strcpy(error, "Error: couldn't load '");
      strcat(error, filename);
      strcat(error, "'");
      return 0;
   }
   result = stb_include_string(text, inject, path_to_includes, filename, error);
   STB_INCLUDE_FREE(text);
   return result;
}

#endif // STB_INCLUDE_IMPLEMENTATION
