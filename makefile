CC = gcc
CFLAGS = -O3
LDLIBS = -lm

raytracer: main.c
	$(CC) $(CFLAGS) main.c -o raytracer $(LDLIBS)

clean:
	rm -f raytracer image.ppm

run: raytracer
	./raytracer > image.ppm
