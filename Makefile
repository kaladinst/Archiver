CC = gcc
CFLAGS = -Wall -Wextra

all: tarsau

tarsau: archiver.c
	$(CC) $(CFLAGS) archiver.c -o tarsau

clean:
	rm -f tarsau *.sau