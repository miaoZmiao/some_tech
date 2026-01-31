#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdint.h>

// --- 1. 目标函数：我们要真正执行的“hello” ---
void my_real_hello(void) {
    printf("Hello from the patched function! (IPI logic delivered)\n");
}

// --- 2. 汇编跳板：模拟内核的 __SCT__ 标签 ---
// 我们预留 5 个字节的 NOP 指令 (0x90)，这足够放下一个相对 JMP 指令
extern void my_tramp(void);
__asm__(
    ".align 4\n"
    "my_tramp:\n"
    "    .byte 0x90, 0x90, 0x90, 0x90, 0x90\n" // 5个NOP占位
    "    ret\n"
);

// --- 3. “手术函数”：模拟 text_poke 和 static_call_update ---
void apply_patch(void *tramp_addr, void *target_func_addr) {
    // A. 找到指令所在的内存页起始地址
    size_t pagesize = sysconf(_SC_PAGESIZE);
    void *page_start = (void *)((uintptr_t)tramp_addr & ~(pagesize - 1));

    // B. 解开内存保护：让只读的代码段变得可写（模拟内核临时映射）
    // 用户态程序 用的 mprotect，这样是在已有的虚拟内存上改
    // 内核态中我们看到的是找一个全新的虚拟地址，映射的是跟目标代码是同一块物理内存，权限是可读写，借助的是MMU硬件，这样就直接改目标代码段了
    if (mprotect(page_start, pagesize, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        perror("mprotect");
        return;
    }

    // C. 计算相对偏移量 (Relative Displacement)
    // 公式：目标地址 - (跳转指令起始地址 + 指令长度)
    int32_t offset = (int32_t)((uintptr_t)target_func_addr - ((uintptr_t)tramp_addr + 5));

    // D. 写入机器码：0xE9 是 JMP 指令的操作码
    unsigned char *ptr = (unsigned char *)tramp_addr;
    ptr[0] = 0xE9; // JMP
    memcpy(ptr + 1, &offset, 4); // 写入 4 字节偏移

    // E. 恢复内存保护
    mprotect(page_start, pagesize, PROT_READ | PROT_EXEC);
    
    printf("[Patch] Successfully redirected my_tramp to my_real_hello\n");
}

int main() {
    printf("Step 1: Calling my_tramp before patch...\n");
    my_tramp(); // 此时是 NOP，什么都不会打印

    printf("\nStep 2: Applying runtime patch...\n");
    apply_patch(my_tramp, my_real_hello);

    printf("\nStep 3: Calling my_tramp after patch...\n");
    my_tramp(); // 此时变成了 JMP，将打印 Hello

    return 0;
}