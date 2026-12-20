DEPFLAGS=-MMD -MP
COMMONFLAGS = -O -g -I.. -Wall -Werror -Wno-comment $(DEPFLAGS)
CFLAGS = $(COMMONFLAGS)
CXXFLAGS = $(COMMONFLAGS)
LDLIBS = -lm

TARGETS := bin/test_c_compilation bin/test_cpp_compilation \
	bin/test_one_image bin/test_one_image16 bin/test_one_imagef \
	bin/test_vorbis \
	bin/test_image_regress bin/test_png_paeth \
	bin/test_simple_image_write
	
DEPS := $(addsuffix .d,$(TARGETS))

.PHONY: all \
	test_image_compile_flags test_image_regress_pngsuite \
	test_vorbis_compile_flags

all: $(TARGETS) | bin

tests: all test_image_regress_pngsuite

release_tests: tests test_image_compile_flags test_vorbis_compile_flags

bin:
	mkdir -p $@

# The "compile flags" tests try all combinations of toggle-able features in
# stb_image and stb_vorbis to make sure those all compile without warnings.
	
test_image_compile_flags:
	/usr/bin/python3 test_image_compile_flags.py

test_vorbis_compile_flags:
	/usr/bin/python3 test_vorbis_compile_flags.py

test_image_regress_pngsuite: bin/test_image_regress
	bin/test_image_regress pngsuite

# Regular programs
define COMPILE_TEST
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)
endef
	
bin/test_c_compilation: CFLAGS += -Wno-unused-function -Wno-unused-variable -DSTB_DIVIDE_TEST
bin/test_c_compilation: ../stb_vorbis.c test_c_compilation.c test_c_lexer.c test_dxt.c test_easyfont.c test_image.c test_image_write.c test_perlin.c test_sprintf.c test_truetype.c test_voxel.c | bin
	$(COMPILE_TEST)

bin/test_cpp_compilation: CXXFLAGS += -DDEFINE_MAIN -Wno-unused-function -Wno-unused-variable -DSTB_DIVIDE_TEST
bin/test_cpp_compilation: test_cpp_compilation.cpp | bin
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

bin/test_one_image: test_one_image.c | bin
	$(COMPILE_TEST)

bin/test_one_image16: test_one_image16.c | bin
	$(COMPILE_TEST)

bin/test_one_imagef: test_one_imagef.c | bin
	$(COMPILE_TEST)

bin/test_vorbis: CFLAGS += -DTEST_VORBIS
bin/test_vorbis: test_vorbis.c ../stb_vorbis.c | bin
	$(COMPILE_TEST)

bin/test_png_paeth: test_png_paeth.c | bin
	$(COMPILE_TEST)

bin/test_image_regress: test_image_regress.c | bin
	$(COMPILE_TEST)
	
bin/test_simple_image_write: test_simple_image_write.c | bin
	$(COMPILE_TEST)

-include $(DEPS)
