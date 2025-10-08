CXX = g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wshadow -Iinclude
LDFLAGS ?=
SRCS = $(wildcard src/*.cpp)
CORE_OBJS = $(filter-out src/main.o,$(SRCS:.cpp=.o))
OBJS = $(SRCS:.cpp=.o)
.PHONY: all test asan clean
all: db_engine
db_engine: $(CORE_OBJS) src/main.o
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
unit: $(CORE_OBJS) tests/unit/test_main.o
	$(CXX) $(CXXFLAGS) -Itests/unit -o $@ $^ $(LDFLAGS)
test: all unit
	./unit
	bash tests/run_all.sh ./db_engine
asan:
	$(MAKE) clean
	$(MAKE) CXXFLAGS="-std=c++17 -O1 -Wall -Wextra -Wpedantic -Wshadow -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer -g" LDFLAGS="-fsanitize=address,undefined" test
clean:
	rm -f db_engine unit src/*.o tests/unit/*.o tests/integration/*.db tests/integration/*.out *.db
