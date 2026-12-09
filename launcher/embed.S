/* 把单文件白板以二进制形式嵌入 PE，运行时不落地源码目录 */
    .section .rodata
    .global html_start
    .global html_end
    .balign 16
html_start:
    .incbin "ClassBoard.html"
html_end:
