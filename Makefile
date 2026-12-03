CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -O2 -fPIC -fvisibility=hidden
LDFLAGS ?= -shared

INCLUDES := -Iinclude

.PHONY: all test demo clean

all: build/libsipr_tps_wafer.so build/sipr_residual_test build/sipr_wafer_demo

build:
	mkdir -p build

build/libsipr_tps_wafer.so: src/sipr_wafer.cpp include/sipr_wafer.h include/sipr_residual.hpp | build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) -o $@ src/sipr_wafer.cpp

build/sipr_residual_test: src/residual_test.cpp include/sipr_residual.hpp | build
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ src/residual_test.cpp

build/sipr_wafer_demo: src/demo_main.cpp include/sipr_wafer.h build/libsipr_tps_wafer.so | build
	$(CXX) $(CXXFLAGS) -fvisibility=default $(INCLUDES) -o $@ src/demo_main.cpp -Lbuild -lsipr_tps_wafer -Wl,-rpath,'$$ORIGIN'

test: all
	./build/sipr_residual_test

demo: all
	./build/sipr_wafer_demo

clean:
	rm -rf build
