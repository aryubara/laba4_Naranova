BINARY     := lab4
GO         := go

.PHONY: all build run bench test race clean

all: build

build:
	$(GO) build -o $(BINARY) .

run: build
	./$(BINARY)

bench:
	$(GO) test -run=^$$ -bench=. -benchmem .

test:
	$(GO) test -v .

race:
	$(GO) test -race -v .

clean:
	rm -f $(BINARY)
