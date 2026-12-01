all:
	$(MAKE) -C src KDIR=$(KDIR)

clean:
	$(MAKE) -C src clean
