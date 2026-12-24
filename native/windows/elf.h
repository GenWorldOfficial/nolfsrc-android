// elf.h -- as much of the ELF format as host/image.cpp reads, for Windows,
// which has no such header.
#ifndef NOLF_ELF_H
#define NOLF_ELF_H
#include <stdint.h>
typedef struct { unsigned char e_ident[16]; uint16_t e_type, e_machine; uint32_t e_version, e_entry, e_phoff, e_shoff,
    e_flags; uint16_t e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx; } Elf32_Ehdr;
typedef struct { uint32_t p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align; } Elf32_Phdr;
typedef struct { uint32_t sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_addralign,
    sh_entsize; } Elf32_Shdr;
typedef struct { uint32_t st_name, st_value, st_size; unsigned char st_info, st_other; uint16_t st_shndx; } Elf32_Sym;
typedef struct { uint32_t r_offset, r_info; int32_t r_addend; } Elf32_Rela;
typedef struct { int32_t d_tag; union { uint32_t d_val, d_ptr; } d_un; } Elf32_Dyn;
#define ELFMAG "\177ELF"
#define SELFMAG 4
#define EI_CLASS 4
#define ELFCLASS32 1
#define EM_X86_64 62
#define PT_LOAD 1
#define PT_DYNAMIC 2
#define PF_X 1
#define PF_W 2
#define PF_R 4
#define SHN_UNDEF 0
#define SHT_SYMTAB 2
#define STT_FUNC 2
#define ELF32_ST_TYPE(i) ((i) & 15)
#define ELF32_R_SYM(i) ((i) >> 8)
#define ELF32_R_TYPE(i) ((unsigned char)(i))
#define DT_NULL 0
#define DT_PLTRELSZ 2
#define DT_HASH 4
#define DT_STRTAB 5
#define DT_SYMTAB 6
#define DT_RELA 7
#define DT_RELASZ 8
#define DT_INIT_ARRAY 25
#define DT_INIT_ARRAYSZ 27
#endif
