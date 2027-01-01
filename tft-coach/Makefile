PYTHON ?= python3
# On a Mac, OpenMP comes from the copy inside PyTorch, so only Apple's command line tools are needed.
ifeq ($(shell uname),Darwin)
OMPDIR := $(shell $(PYTHON) -c "import os, torch; print(os.path.join(os.path.dirname(torch.__file__), 'lib'))")
CXXFLAGS ?= -std=c++17 -O3 -mcpu=native -ffast-math -Xclang -fopenmp -fPIC -Wall
LDLIBS ?= -L$(OMPDIR) -lomp -Wl,-rpath,$(OMPDIR)
else
CXXFLAGS ?= -std=c++17 -O3 -march=native -ffast-math -fopenmp -fPIC -Wall
endif
build/libtft.so: $(wildcard engine/*)
	mkdir -p build && $(CXX) $(CXXFLAGS) -shared -o $@ engine/api.cpp $(LDLIBS)
clean:
	rm -rf build
# Browser build. Needs: pip install ziglang
web/tft.wasm: $(wildcard engine/*)
	$(PYTHON) -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O3 -ffast-math -fno-exceptions -fno-rtti -msimd128 -s -o $@ engine/wasm.cpp

# Self-play study tool used by train/lessons.py
build/study: $(wildcard engine/*)
	$(CXX) -std=c++17 -O3 -march=native -ffast-math -Wno-attributes -o $@ engine/study.cpp
