#!/bin/bash
# Prepara os testes do Sega CD em /root/indigo-env/roms/segacd (ou na pasta dada). Sem a BIOS de verdade (que é
# do usuário), a régua é:
#  1. uma BIOS de teste escrita aqui (t7_segacd_main.c/sub.c/crt.s, montada com o gcc do m68k-linux-gnu): o 68000
#     principal sobe o sub-CPU, que lê setores do disco pelo CDD/CDC (host e DMA para PRG-RAM, Word RAM 2M/1M e
#     PCM), testa a Word RAM 2M/1M, o ASIC de rotação, o temporizador, o PCM e o CD-DA;
#  2. um disco sintético (teste.cue: faixa de dados Mode 1 e duas de áudio com pregap) gerado por t7_segacd_gera.py;
#  3. o gabarito (native/tests/gabarito/segacd, veja tools/gabarito.sh): as respostas do Genesis Plus GX com essa
#     BIOS e esse disco (quadros, som e testes de unidade do ASIC e do PCM), gravadas pelo Índigo na 2.8.2.
# O indigo-t7_segacd compara quadros e som com o gabarito e confere os valores que a BIOS de teste deixa na RAM.
# Não compila nem roda outros emuladores. Precisa de gcc-m68k-linux-gnu e python3.
set -e
D=${1:-/root/indigo-env/roms/segacd}
SRC=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$D/build" "$D/ref"
cd "$D/build"

python3 -I "$SRC/t7_segacd_gera.py" "$D/build" > /dev/null
cp teste.cue teste1.bin teste2.bin teste3.bin "$D/"

CC="m68k-linux-gnu-gcc -m68000 -Os -ffreestanding -fno-builtin -nostdlib -fomit-frame-pointer -fno-pic -fno-pie
    -fno-stack-protector -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -I$SRC -I$D/build"

cat > lib.c <<'FIM'
/* memcpy/memset que o gcc pode chamar (cópia de vetores iniciados) */
void* memcpy(void* d, const void* s, unsigned long n) { char* a = d; const char* b = s; while (n--) *a++ = *b++; return d; }
void* memset(void* d, int c, unsigned long n) { char* a = d; while (n--) *a++ = (char)c; return d; }
FIM

cat > sub.ld <<'FIM'
/* sub-CPU: código em PRG-RAM 0 (vetores primeiro), variáveis em 0x70000 (fora da área protegida do teste) */
MEMORY { PRG (rwx) : ORIGIN = 0x0, LENGTH = 0x1E000  VAR (rw) : ORIGIN = 0x70000, LENGTH = 0xC000 }
SECTIONS {
  .text : { *(.vectors) *(.text*) *(.rodata*) *(.data*) } > PRG
  .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(2); __bss_end = .; } > VAR
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
FIM
cat > main.ld <<'FIM'
/* principal: BIOS de 128 KB em 0, variáveis na RAM principal */
MEMORY { ROM (rx) : ORIGIN = 0x0, LENGTH = 0x20000  RAM (rw) : ORIGIN = 0xFF0000, LENGTH = 0x8000 }
SECTIONS {
  .text : { *(.vectors) *(.text*) *(.rodata*) . = ALIGN(2); } > ROM
  .data : { __data_start = .; *(.data*) . = ALIGN(2); __data_end = .; } > RAM AT > ROM
  __data_load = LOADADDR(.data);
  .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(2); __bss_end = .; } > RAM
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
FIM

# sub-CPU
$CC -c "$SRC/t7_segacd_sub.c" -o sub.o
$CC -c t7_segacd_seno.c -o seno.o
$CC -c lib.c -o lib.o
m68k-linux-gnu-as -m68000 --defsym SUB=1 "$SRC/t7_segacd_crt.s" -o crt_sub.o
m68k-linux-gnu-ld -T sub.ld crt_sub.o sub.o seno.o lib.o -o sub.elf
m68k-linux-gnu-objcopy -O binary sub.elf sub.bin
# principal (com o sub.bin dentro)
$CC -c "$SRC/t7_segacd_main.c" -o main.o
m68k-linux-gnu-as -m68000 -I . "$SRC/t7_segacd_crt.s" -o crt_main.o
m68k-linux-gnu-ld -T main.ld crt_main.o main.o lib.o -o bios.elf
m68k-linux-gnu-objcopy -O binary bios.elf bios.bin
python3 -I -c "
import sys
b = open('bios.bin','rb').read()
assert len(b) <= 0x20000, 'BIOS de teste maior que 128 KB'
b = b + b'\xff' * (0x20000 - len(b))
assert b[0x100:0x104] == b'SEGA' and b[0x180:0x182] == b'BR' and b[0x1F0:0x1F1] == b'U', 'cabeçalho errado'
open('$D/bios_teste.bin','wb').write(b)
"
# respostas de referência: o gabarito (native/tests/gabarito/segacd: hash dos quadros, som dos trechos de PCM e
# CD-DA e os casos de unidade do ASIC e do PCM), em vez de compilar outros emuladores
cd "$D"
HERE=$SRC
. "$SRC/gabarito.sh"
gab_copia segacd
gab_roms segacd bios_teste.bin teste1.bin teste2.bin teste3.bin
echo "testes do Sega CD prontos em $D"
