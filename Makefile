CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -pthread -Iinclude
LDFLAGS := -pthread
NCURSES_CFLAGS := $(shell pkg-config --cflags ncursesw 2>/dev/null)
NCURSES_LIBS := $(shell pkg-config --libs ncursesw 2>/dev/null)

SOURCES := src/main.cpp src/server.cpp src/process_server.cpp src/client.cpp src/thread_pool.cpp src/connection_pool.cpp
OBJECTS := $(SOURCES:.cpp=.o)

.PHONY: all clean ncurses
all: server

server: $(OBJECTS)
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

ncurses: CXXFLAGS += -DUSE_NCURSES $(NCURSES_CFLAGS)
ncurses: LDFLAGS += $(NCURSES_LIBS)
ncurses: clean server

clean:
	rm -f $(OBJECTS) server
