#ifndef _WIN32
#define _GNU_SOURCE
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>
#else
#include <windows.h>
#endif
#include <openssl/evp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* The build seals the final file with just this field zeroed. The installer
 * protects the entire image (including this verifier) and its parent path. */
static const struct {
    unsigned char marker[24];
    unsigned char digest[32];
} reference = {"Autobricks.KpqC.POST.v1:", {0}};

#ifdef _WIN32
static FILE *open_image(uint64_t *offset)
{
    HMODULE module;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCWSTR)&reference, &module))
        return NULL;
    const unsigned char *base = (const unsigned char *)module;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)base;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
    uintptr_t rva = (uintptr_t)reference.digest - (uintptr_t)base;
    for (unsigned int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++) {
        if (rva < section->VirtualAddress ||
            rva - section->VirtualAddress >= section->SizeOfRawData)
            continue;
        *offset = section->PointerToRawData + (rva - section->VirtualAddress);
        wchar_t path[32768];
        DWORD len = GetModuleFileNameW(module, path, 32768);
        return len && len < 32768 ? _wfopen(path, L"rb") : NULL;
    }
    return NULL;
}
#else
/* Resolve the mapping containing the reference, including PIE hosts and
 * symlinked modules. Reject a pathname now pointing at a different inode. */
static FILE *open_image(uint64_t *offset)
{
    FILE *maps = fopen("/proc/self/maps", "r");
    if (!maps)
        return NULL;
    FILE *file = NULL;
    unsigned long address = (unsigned long)reference.digest;
    char line[8192];
    while (fgets(line, sizeof(line), maps)) {
        unsigned long start, end, pos, inode;
        unsigned int maj, min;
        int path = 0;
        if (sscanf(line, "%lx-%lx %*s %lx %x:%x %lu %n",
                   &start, &end, &pos, &maj, &min, &inode, &path) != 6 ||
            address < start || address >= end || line[path] != '/')
            continue;
        line[strcspn(line, "\n")] = 0;
        file = fopen(line + path, "rb");
        struct stat st;
        if (file && (fstat(fileno(file), &st) || !S_ISREG(st.st_mode) ||
                     st.st_ino != inode || major(st.st_dev) != maj ||
                     minor(st.st_dev) != min || (st.st_mode & (S_IWGRP | S_IWOTH)))) {
            fclose(file);
            file = NULL;
        }
        *offset = pos + (address - start);
        break;
    }
    fclose(maps);
    return file;
}
#endif

int kpqc_image_valid(const EVP_MD *sha256)
{
    uint64_t offset = 0;
    FILE *file = open_image(&offset);
    if (!file)
        return 0;
    unsigned char block[16384], digest[32], expected[32];
    const volatile unsigned char *slot = reference.digest;
    for (size_t i = 0; i < sizeof(expected); i++)
        expected[i] = slot[i];
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    int ok = ctx && EVP_DigestInit_ex(ctx, sha256, NULL);
    uint64_t position = 0;
    size_t n;
    while (ok && (n = fread(block, 1, sizeof(block), file)) != 0) {
        for (uint64_t i = position > offset ? position : offset;
             i < position + n && i < offset + sizeof(expected); i++) {
            if (block[i - position] != expected[i - offset])
                ok = 0;
            block[i - position] = 0;
        }
        position += n;
        ok = ok && EVP_DigestUpdate(ctx, block, n);
    }
    ok = ok && feof(file) && !ferror(file) && position >= offset + sizeof(expected) &&
         EVP_DigestFinal_ex(ctx, digest, NULL) &&
         CRYPTO_memcmp(digest, expected, sizeof(expected)) == 0;
    EVP_MD_CTX_free(ctx);
    return fclose(file) == 0 && ok;
}
