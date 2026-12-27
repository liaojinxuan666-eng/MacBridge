#include "MBFishhook.h"

#ifdef __APPLE__
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <mach/vm_map.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>

typedef struct mb_rebinding_node {
    mb_rebinding_t           *rebindings;
    size_t                    count;
    struct mb_rebinding_node *next;
} mb_rebinding_node_t;

static mb_rebinding_node_t *g_rebindings_head = NULL;

static int prepend_rebindings(mb_rebinding_node_t **head, const mb_rebinding_t *rebindings, size_t count) {
    mb_rebinding_node_t *node = (mb_rebinding_node_t *)malloc(sizeof(mb_rebinding_node_t));
    if (!node) return -1;
    node->rebindings = (mb_rebinding_t *)malloc(count * sizeof(mb_rebinding_t));
    if (!node->rebindings) {
        free(node);
        return -1;
    }
    memcpy(node->rebindings, rebindings, count * sizeof(mb_rebinding_t));
    node->count = count;
    node->next = *head;
    *head = node;
    return 0;
}

static void patch_symbol_pointer_section(
    const mb_rebinding_node_t *rebindings_head,
    const struct section_64   *sect,
    intptr_t                   slide,
    const struct nlist_64     *symtab,
    const char                *strtab,
    const uint32_t            *indirect_symtab)
{
    uint32_t *indirect_indices = (uint32_t *)indirect_symtab + sect->reserved1;
    void **bindings = (void **)((uintptr_t)slide + (uintptr_t)sect->addr);
    size_t count = (size_t)(sect->size / sizeof(void *));

    /* Check if any symbol in this section actually matches before changing page protection */
    int any_match = 0;
    for (size_t i = 0; i < count && !any_match; ++i) {
        uint32_t sym_idx = indirect_indices[i];
        if (sym_idx == INDIRECT_SYMBOL_ABS || sym_idx == INDIRECT_SYMBOL_LOCAL ||
            sym_idx == (INDIRECT_SYMBOL_LOCAL | INDIRECT_SYMBOL_ABS)) {
            continue;
        }
        uint32_t strx = symtab[sym_idx].n_un.n_strx;
        const char *sym_name = strtab + strx;
        if (sym_name[0] == '\0' || sym_name[1] == '\0') continue;

        for (const mb_rebinding_node_t *cur = rebindings_head; cur; cur = cur->next) {
            for (size_t j = 0; j < cur->count; ++j) {
                if (strcmp(&sym_name[1], cur->rebindings[j].name) == 0) {
                    any_match = 1;
                    break;
                }
            }
            if (any_match) break;
        }
    }
    if (!any_match) return;

    /* Temporarily make __DATA_CONST / __GOT writable if needed */
    kern_return_t kr = vm_protect(
        mach_task_self(),
        (vm_address_t)bindings,
        (vm_size_t)sect->size,
        false,
        VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY);
    if (kr != KERN_SUCCESS) {
        /* Fallback without VM_PROT_COPY on writable __DATA */
        (void)vm_protect(
            mach_task_self(),
            (vm_address_t)bindings,
            (vm_size_t)sect->size,
            false,
            VM_PROT_READ | VM_PROT_WRITE);
    }

    for (size_t i = 0; i < count; ++i) {
        uint32_t sym_idx = indirect_indices[i];
        if (sym_idx == INDIRECT_SYMBOL_ABS || sym_idx == INDIRECT_SYMBOL_LOCAL ||
            sym_idx == (INDIRECT_SYMBOL_LOCAL | INDIRECT_SYMBOL_ABS)) {
            continue;
        }
        uint32_t strx = symtab[sym_idx].n_un.n_strx;
        const char *sym_name = strtab + strx;
        if (sym_name[0] == '\0' || sym_name[1] == '\0') continue;

        for (const mb_rebinding_node_t *cur = rebindings_head; cur; cur = cur->next) {
            int matched = 0;
            for (size_t j = 0; j < cur->count; ++j) {
                if (strcmp(&sym_name[1], cur->rebindings[j].name) == 0) {
                    if (cur->rebindings[j].replaced != NULL &&
                        bindings[i] != cur->rebindings[j].replacement) {
                        *(cur->rebindings[j].replaced) = bindings[i];
                    }
                    bindings[i] = cur->rebindings[j].replacement;
                    matched = 1;
                    break;
                }
            }
            if (matched) break;
        }
    }
}

static void rebind_symbols_for_image_node(const mb_rebinding_node_t *head,
                                          const struct mach_header *header,
                                          intptr_t slide) {
    if (!header || header->magic != MH_MAGIC_64) return;
    Dl_info info;
    if (dladdr(header, &info) == 0) return;

    const struct segment_command_64 *linkedit_seg = NULL;
    const struct symtab_command *symtab_cmd = NULL;
    const struct dysymtab_command *dysymtab_cmd = NULL;

    uintptr_t cur = (uintptr_t)header + sizeof(struct mach_header_64);
    for (uint32_t i = 0; i < header->ncmds; ++i) {
        const struct load_command *lc = (const struct load_command *)cur;
        if (lc->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *seg = (const struct segment_command_64 *)cur;
            if (strcmp(seg->segname, SEG_LINKEDIT) == 0) {
                linkedit_seg = seg;
            }
        } else if (lc->cmd == LC_SYMTAB) {
            symtab_cmd = (const struct symtab_command *)cur;
        } else if (lc->cmd == LC_DYSYMTAB) {
            dysymtab_cmd = (const struct dysymtab_command *)cur;
        }
        cur += lc->cmdsize;
    }

    if (!linkedit_seg || !symtab_cmd || !dysymtab_cmd || !dysymtab_cmd->nindirectsyms) {
        return;
    }

    uintptr_t linkedit_base = (uintptr_t)slide + linkedit_seg->vmaddr - linkedit_seg->fileoff;
    const struct nlist_64 *symtab = (const struct nlist_64 *)(linkedit_base + symtab_cmd->symoff);
    const char *strtab = (const char *)(linkedit_base + symtab_cmd->stroff);
    const uint32_t *indirect_symtab = (const uint32_t *)(linkedit_base + dysymtab_cmd->indirectsymoff);

    cur = (uintptr_t)header + sizeof(struct mach_header_64);
    for (uint32_t i = 0; i < header->ncmds; ++i) {
        const struct load_command *lc = (const struct load_command *)cur;
        if (lc->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *seg = (const struct segment_command_64 *)cur;
            if (strcmp(seg->segname, SEG_DATA) == 0 ||
                strcmp(seg->segname, "__DATA_CONST") == 0 ||
                strcmp(seg->segname, "__AUTH_CONST") == 0) {
                const struct section_64 *sects = (const struct section_64 *)(cur + sizeof(struct segment_command_64));
                for (uint32_t s = 0; s < seg->nsects; ++s) {
                    uint32_t stype = sects[s].flags & SECTION_TYPE;
                    if (stype == S_LAZY_SYMBOL_POINTERS || stype == S_NON_LAZY_SYMBOL_POINTERS) {
                        patch_symbol_pointer_section(head, &sects[s], slide, symtab, strtab, indirect_symtab);
                    }
                }
            }
        }
        cur += lc->cmdsize;
    }
}

static void on_dyld_image_added(const struct mach_header *mh, intptr_t vmaddr_slide) {
    rebind_symbols_for_image_node(g_rebindings_head, mh, vmaddr_slide);
}

int mb_rebind_symbols_image(const void *header, intptr_t slide,
                            const mb_rebinding_t *rebindings, size_t count) {
    if (!header || !rebindings || count == 0) return -1;
    mb_rebinding_node_t temp_node;
    temp_node.rebindings = (mb_rebinding_t *)rebindings;
    temp_node.count = count;
    temp_node.next = NULL;
    rebind_symbols_for_image_node(&temp_node, (const struct mach_header *)header, slide);
    return 0;
}

int mb_rebind_symbols(const mb_rebinding_t *rebindings, size_t count) {
    if (!rebindings || count == 0) return -1;
    int first_registration = (g_rebindings_head == NULL);
    if (prepend_rebindings(&g_rebindings_head, rebindings, count) != 0) return -1;

    if (first_registration) {
        _dyld_register_func_for_add_image(on_dyld_image_added);
    } else {
        uint32_t n = _dyld_image_count();
        for (uint32_t i = 0; i < n; ++i) {
            on_dyld_image_added(_dyld_get_image_header(i), _dyld_get_image_vmaddr_slide(i));
        }
    }
    return 0;
}

#else
/* Non-Apple stub so the file compiles cleanly if referenced on Linux */
int mb_rebind_symbols(const mb_rebinding_t *rebindings, size_t count) {
    (void)rebindings; (void)count;
    return 0;
}
int mb_rebind_symbols_image(const void *header, intptr_t slide,
                            const mb_rebinding_t *rebindings, size_t count) {
    (void)header; (void)slide; (void)rebindings; (void)count;
    return 0;
}
#endif
