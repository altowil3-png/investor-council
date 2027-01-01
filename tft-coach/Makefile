CXXFLAGS ?= -std=c++17 -O3 -march=native -ffast-math -fopenmp -fPIC -Wall
build/libtft.so: $(wildcard engine/*)
	mkdir -p build && $(CXX) $(CXXFLAGS) -shared -o $@ engine/api.cpp
clean:
	rm -rf build
# Browser build. Needs: pip install ziglang
web/tft.wasm: $(wildcard engine/*)
	$(PYTHON) -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O3 -ffast-math -fno-exceptions -fno-rtti -msimd128 -s -o $@ engine/wasm.cpp
PYTHON ?= python3

# Self-play study tool used by train/lessons.py
build/study: $(wildcard engine/*)
	$(CXX) -std=c++17 -O3 -march=native -ffast-math -Wno-attributes -o $@ engine/study.cpp
