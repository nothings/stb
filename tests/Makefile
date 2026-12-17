COMMONFLAGS = -I.. -Wall -Werror -Wno-comment -DSTB_DIVIDE_TEST
CFLAGS = $(COMMONFLAGS)
CXXFLAGS = $(COMMONFLAGS)
LDLIBS = -lm

TARGETS := bin/test_c_compilation bin/test_cpp_compilation
DEPS := $(addsuffix .d,$(TARGETS))

all: $(TARGETS) | bin

bin:
	mkdir -p $@

bin/test_c_compilation: CFLAGS += -Wno-unused-function -Wno-unused-variable
bin/test_c_compilation: ../stb_vorbis.c test_c_compilation.c test_c_lexer.c test_dxt.c test_easyfont.c test_image.c test_image_write.c test_perlin.c test_sprintf.c test_truetype.c test_voxel.c | bin
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

bin/test_cpp_compilation: CXXFLAGS += -DDEFINE_MAIN -Wno-unused-function -Wno-unused-variable
bin/test_cpp_compilation: test_cpp_compilation.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)
