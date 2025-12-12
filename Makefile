SEX=./sex
BUILD=./build
LIB=./lib
INCLUDE=./include

CFLAGS += -I $(INCLUDE)

LINKFLAGS =
LINKFLAGS += -L$(LIB) -lsiom
LINKFLAGS += -lm

$(BUILD)/%.o: %.c
	$(LINK.o) $(CFLAGS) $(LOADLIBES) $(LDLIBS) $^ -c -o $@ 

$(BUILD)/demo: demo.c $(LIB)/libsiom.a
	$(CC) -o $@ $(CFLAGS) $< $(LINKFLAGS)
$(LIB)/libsiom.a: $(BUILD)/siom.o
	$(AR) rcs $@ $^

$(BUILD)/siom.o: siom.c

.PHONY: clean
clean: 
	$(RM) $(BUILD)/demo $(BUILD)/*.o $(LIB)/*.a
