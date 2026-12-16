pasta: src/pasta.c src/core.c src/int.c src/parse.c src/vars.c src/base.c src/model.c src/ir.c ../alphabetti/libalphabetti.a
	$(CC) -Wall -Wunused -g $^ -o $@

clean:
	rm pasta
