GO ?= go

all: 2048

2048: main.go game.go go.mod
	$(GO) build -trimpath -ldflags="-s -w" -o 2048 .

test:
	$(GO) vet ./...
	$(GO) test -v ./...

run: 2048
	./2048

clean:
	rm -f 2048

.PHONY: all test run clean
