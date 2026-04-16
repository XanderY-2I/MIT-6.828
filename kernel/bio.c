// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBKT 61

struct bucket {
  struct spinlock lock;
  struct buf head;
};

struct {
  struct spinlock lock;
  struct buf buf[NBUF];
  struct bucket bkt[NBKT];
} bcache;

static uint
bhash(uint dev, uint blockno)
{
  return (dev ^ blockno) % NBKT;
}

static void
blist_remove(struct buf *b)
{
  b->next->prev = b->prev;
  b->prev->next = b->next;
}

static void
blist_insert(struct buf *head, struct buf *b)
{
  b->next = head->next;
  b->prev = head;
  head->next->prev = b;
  head->next = b;
}

void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");

  for(int i = 0; i < NBKT; i++){
    initlock(&bcache.bkt[i].lock, "bcache.bucket");
    bcache.bkt[i].head.prev = &bcache.bkt[i].head;
    bcache.bkt[i].head.next = &bcache.bkt[i].head;
  }

  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    initsleeplock(&b->lock, "buffer");
    b->refcnt = 0;
    b->valid = 0;
    b->dev = (uint)-1;
    b->blockno = 0;
    blist_insert(&bcache.bkt[0].head, b);
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;
  uint h = bhash(dev, blockno);

  while(1){
    acquire(&bcache.bkt[h].lock);
    for(b = bcache.bkt[h].head.next; b != &bcache.bkt[h].head; b = b->next){
      if(b->dev == dev && b->blockno == blockno){
        b->refcnt++;
        release(&bcache.bkt[h].lock);
        acquiresleep(&b->lock);
        return b;
      }
    }

    for(b = bcache.bkt[h].head.next; b != &bcache.bkt[h].head; b = b->next){
      if(b->refcnt == 0){
        blist_remove(b);
        b->dev = dev;
        b->blockno = blockno;
        b->valid = 0;
        b->refcnt = 1;
        blist_insert(&bcache.bkt[h].head, b);
        release(&bcache.bkt[h].lock);
        acquiresleep(&b->lock);
        return b;
      }
    }
    release(&bcache.bkt[h].lock);

    struct buf *victim = 0;
    int vb = -1;
    for(int i = 0; i < NBKT; i++){
      if(i == (int)h)
        continue;
      acquire(&bcache.bkt[i].lock);
      for(b = bcache.bkt[i].head.next; b != &bcache.bkt[i].head; b = b->next){
        if(b->refcnt == 0){
          victim = b;
          vb = i;
          blist_remove(victim);
          break;
        }
      }
      release(&bcache.bkt[i].lock);
      if(victim)
        break;
    }

    if(victim == 0)
      panic("bget: no buffers");

    acquire(&bcache.bkt[h].lock);
    for(b = bcache.bkt[h].head.next; b != &bcache.bkt[h].head; b = b->next){
      if(b->dev == dev && b->blockno == blockno){
        b->refcnt++;
        release(&bcache.bkt[h].lock);

        acquire(&bcache.bkt[vb].lock);
        blist_insert(&bcache.bkt[vb].head, victim);
        release(&bcache.bkt[vb].lock);

        acquiresleep(&b->lock);
        return b;
      }
    }

    victim->dev = dev;
    victim->blockno = blockno;
    victim->valid = 0;
    victim->refcnt = 1;
    blist_insert(&bcache.bkt[h].head, victim);
    release(&bcache.bkt[h].lock);

    acquiresleep(&victim->lock);
    return victim;
  }
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  uint h = bhash(b->dev, b->blockno);
  acquire(&bcache.bkt[h].lock);
  b->refcnt--;
  release(&bcache.bkt[h].lock);
}

void
bpin(struct buf *b) {
  uint h = bhash(b->dev, b->blockno);
  acquire(&bcache.bkt[h].lock);
  b->refcnt++;
  release(&bcache.bkt[h].lock);
}

void
bunpin(struct buf *b) {
  uint h = bhash(b->dev, b->blockno);
  acquire(&bcache.bkt[h].lock);
  b->refcnt--;
  release(&bcache.bkt[h].lock);
}


