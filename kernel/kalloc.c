// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

#ifdef LAB_PGTBL
#define NSUPERPAGE 4

struct {
  struct spinlock lock;
  struct run *freelist;
  uint64 start;
  uint64 end;
  int npages;
  int refcnt[NSUPERPAGE];
} supermem;

static void superfreerange(void *pa_start, void *pa_end);
#endif

void
kinit()
{
  initlock(&kmem.lock, "kmem");
#ifdef LAB_PGTBL
  initlock(&supermem.lock, "supermem");

  uint64 start = ((uint64)PHYSTOP - NSUPERPAGE * SUPERPGSIZE) & ~(SUPERPGSIZE - 1);
  uint64 minstart = SUPERPGROUNDUP((uint64)end);
  if(start < minstart)
    start = minstart;

  supermem.start = start;
  supermem.end = PHYSTOP;
  supermem.npages = (supermem.end - supermem.start) / SUPERPGSIZE;
  for(int i = 0; i < NSUPERPAGE; i++)
    supermem.refcnt[i] = 0;

  freerange(end, (void*)start);
  superfreerange((void*)start, (void*)PHYSTOP);
#else
  freerange(end, (void*)PHYSTOP);
#endif
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

#ifdef LAB_PGTBL
static void
superfreerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)SUPERPGROUNDUP((uint64)pa_start);
  for(; p + SUPERPGSIZE <= (char*)pa_end; p += SUPERPGSIZE)
    superfree(p);
}
#endif

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

#ifdef LAB_PGTBL
void
superfree(void *pa)
{
  struct run *r;
  int idx;

  if(((uint64)pa % SUPERPGSIZE) != 0 ||
     (uint64)pa < supermem.start || (uint64)pa >= supermem.end)
    panic("superfree");

  idx = ((uint64)pa - supermem.start) / SUPERPGSIZE;
  if(idx < 0 || idx >= supermem.npages)
    panic("superfree");

  memset(pa, 1, SUPERPGSIZE);
  r = (struct run*)pa;

  acquire(&supermem.lock);
  if(supermem.refcnt[idx] != 0)
    panic("superfree refcnt");
  r->next = supermem.freelist;
  supermem.freelist = r;
  release(&supermem.lock);
}

void *
superalloc(void)
{
  struct run *r;
  int idx;

  acquire(&supermem.lock);
  r = supermem.freelist;
  if(r){
    supermem.freelist = r->next;
    idx = ((uint64)r - supermem.start) / SUPERPGSIZE;
    if(idx < 0 || idx >= supermem.npages)
      panic("superalloc");
    supermem.refcnt[idx] = 1;
  }
  release(&supermem.lock);

  if(r)
    memset((char*)r, 5, SUPERPGSIZE);
  return (void*)r;
}

void
superincref(uint64 pa)
{
  int idx;

  if((pa % SUPERPGSIZE) != 0 || pa < supermem.start || pa >= supermem.end)
    panic("superincref");

  idx = (pa - supermem.start) / SUPERPGSIZE;
  if(idx < 0 || idx >= supermem.npages)
    panic("superincref");

  acquire(&supermem.lock);
  if(supermem.refcnt[idx] <= 0)
    panic("superincref refcnt");
  supermem.refcnt[idx]++;
  release(&supermem.lock);
}

void
superdecref(uint64 pa)
{
  struct run *r;
  int idx;

  if((pa % SUPERPGSIZE) != 0 || pa < supermem.start || pa >= supermem.end)
    panic("superdecref");

  idx = (pa - supermem.start) / SUPERPGSIZE;
  if(idx < 0 || idx >= supermem.npages)
    panic("superdecref");

  acquire(&supermem.lock);
  if(supermem.refcnt[idx] <= 0)
    panic("superdecref refcnt");
  supermem.refcnt[idx]--;
  if(supermem.refcnt[idx] == 0){
    memset((void*)pa, 1, SUPERPGSIZE);
    r = (struct run*)pa;
    r->next = supermem.freelist;
    supermem.freelist = r;
  }
  release(&supermem.lock);
}
#endif

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
