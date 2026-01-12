object = test.o co.o
test:$(object)
	gcc $(object) -o test
$(object):co.h
.PHONY:clean
clean:
	rm -f *.o
.PHONY:run
run:
	./test
