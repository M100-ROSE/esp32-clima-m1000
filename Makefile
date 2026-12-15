# Build de host (testes) — no Windows use: g++ -std=c++17 -O2 -Wall -o clima_test.exe tests/test_clima.cpp
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra

all: clima_test

clima_test: tests/test_clima.cpp src/clima.hpp
	$(CXX) $(CXXFLAGS) -o clima_test tests/test_clima.cpp

test: clima_test
	./clima_test

clean:
	rm -f clima_test clima_test.exe

.PHONY: all test clean
