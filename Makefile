CC ?= cc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic
CPPFLAGS += -Icore -Imodels
.PHONY: all test demos render
all: test
build:
	mkdir -p build
build/train: tools/train.c core/artist.c core/artist.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) tools/train.c core/artist.c -lm -o $@
build/check: tests/check.c core/artist.c core/artist.h models/tide.h models/lattice.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/check.c core/artist.c -lm -o $@
test: build/check build/train digits
	./build/check
	./build/train examples/response.csv build/response.h
demos: build/train
	./build/train tide models/tide.h
	./build/train lattice models/lattice.h
render:
	sh tests/gl_check.sh

XR_SRC = android/app/src/main/cpp
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Wpedantic -Werror
.PHONY: digits hands
build/%_check: tests/%_check.cpp $(wildcard $(XR_SRC)/*.h) core/artist.h | build
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -I$(XR_SRC) $< -o $@
digits: build/finger_check build/expression_check build/voice_check
	./build/finger_check
	./build/expression_check
	./build/voice_check
hands: build/hand_check
	./build/hand_check

.PHONY: contact material-board
build/membrane_check: tests/membrane_trace.h core/membrane.h core/material.h core/chimes.h models/nacre.h models/ember.h
contact: build/membrane_check
	./build/membrane_check
material-board:
	python3 bare/verify.py
test: contact
