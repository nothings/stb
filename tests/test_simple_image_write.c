#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../stb_image_write.h"

// make the sizes odd and non-pow2 on purpose
#define WIDTH 33
#define HEIGHT 31

int main()
{
   unsigned char buf[WIDTH * HEIGHT * 4];
   int x, y;

   // make a RGB test image that has x=red y=green
   // this is suitable to detect both color channel swaps and image flips
   for (y = 0; y < HEIGHT; ++y) {
      unsigned char *row = buf + y * WIDTH * 3;
      for (x = 0; x < WIDTH; ++x) {
         row[x*3 + 0] = (unsigned char) (x * 255 / WIDTH);
         row[x*3 + 1] = (unsigned char) (y * 255 / HEIGHT);
         row[x*3 + 2] = 0;
      }
   }

   stbi_write_png("simple_rgb.png", WIDTH, HEIGHT, 3, buf, 0);
   stbi_write_bmp("simple_rgb.bmp", WIDTH, HEIGHT, 3, buf);
   stbi_write_tga("simple_rgb.tga", WIDTH, HEIGHT, 3, buf);
   stbi_write_jpg("simple_rgb.jpg", WIDTH, HEIGHT, 3, buf, 85);
   
   return 0;
}
