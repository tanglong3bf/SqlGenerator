src_objects = $(patsubst ../src/%.cc,%.o,$(wildcard ../src/*.cc))
objects = $(src_objects) test.o
FLAGS = -g -Wall -Wextra -std=c++2a
headers = $(wildcard ../src/*.h)

vpath % ../src:.

test: $(objects)
	g++ -o $@ $^ -ljsoncpp -ldrogon -ltrantor -luuid -lz -lcrypto
$(src_objects): %.o: %.cc $(headers)
	g++ $(FLAGS) -c $<
test.o: test.cc $(headers)
	g++ $(FLAGS) -c $<

.PHONY: run clean
run: test
	./test
clean:
	rm -f $(objects) test
