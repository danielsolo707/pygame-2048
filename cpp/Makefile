# 2048 -- terminal edition (classic object-oriented C++)
CXX      ?= g++
CXXFLAGS ?= -std=c++11 -O2 -Wall -Wextra

2048: main.cpp
	$(CXX) $(CXXFLAGS) -o $@ main.cpp

.PHONY: run test clean
run: 2048
	./2048

test: 2048
	./2048 --self-test

clean:
	rm -f 2048 .2048-best
