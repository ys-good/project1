

#指定终极目标 => 最终生成的可执行文件名 main
TARGET:=main

#指定编译器 arm-linux-gcc 
CC:=arm-linux-gcc

#指定可执行文件存放路径,当前目录下的 bin 目录
BIN:=./bin

#Include 本身是一个变量赋值为 -I. ,然后追加赋值 即包含头文件的路径
Include:=-I ./inc

#获取各个文件下面的所有的.c 
Source:=$(wildcard ./src/*.c)

#将所有的.c替换为所有的.o  , 切记:patsubst 不能有空格
Dest:=$(patsubst %.c,%.o,$(Source)) 

$(TARGET):$(Dest)
	$(CC) $^ -o $@ $(Include) $(LIB) -pthread
	rm $(Dest)
	mv $(TARGET) $(BIN)
	
%.o:%.c 
	$(CC) -c $< -o $@ $(Include) $(LIB) -pthread  

#依赖关系 所有的目标依赖于OBJS 
clean: 
	rm $(Dest) 

	









