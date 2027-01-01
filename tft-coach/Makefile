CXXFLAGS ?= -std=c++17 -O3 -march=native -ffast-math -fopenmp -fPIC -Wall
build/libtft.so: $(wildcard engine/*)
	mkdir -p build && $(CXX) $(CXXFLAGS) -shared -o $@ engine/api.cpp
clean:
	rm -rf build
