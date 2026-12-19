#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

typedef void (*kernel)(const void *, const void *, void *, size_t);
#define KERNEL(arm, variant) extern void arm ## _avg_u ## variant(const void *, const void *, void *, size_t)
#define VARIANT(bits) KERNEL(base,bits); KERNEL(patched,bits); KERNEL(llvm,bits);
VARIANT(8) VARIANT(16) VARIANT(32)
static volatile unsigned char sink;
static uint64_t state = UINT64_C(0x8ac5f1eb43e805e7);
static uint32_t next(void) {
    state ^= state << 13; state ^= state >> 7; state ^= state << 17;
    return (uint32_t)state;
}
static uint32_t load(const unsigned char *p, size_t b) {
    uint32_t x=0;
    memcpy(&x,p,b);  /* Apple Silicon and the Linux x86 harness are little-endian. */
    return x;
}
static void save(unsigned char *p, uint32_t x, size_t b) {
    memcpy(p,&x,b);
}
struct guarded {
    unsigned char *map, *start, *end;
    size_t total;
};
static struct guarded buffer(size_t need) {
    const size_t page=(size_t)sysconf(_SC_PAGESIZE);
    const size_t usable=(need+page-1)/page*page;
    const size_t total=usable+2*page;
    unsigned char *p=mmap(NULL,total,PROT_NONE,MAP_PRIVATE|MAP_ANON,-1,0);
    if (p==MAP_FAILED || mprotect(p+page,usable,PROT_READ|PROT_WRITE)) { perror("guarded mmap"); exit(1); }
    return (struct guarded){p,p+page,p+page+usable,total};
}
static void fail(const char *name, size_t n, size_t i, uint32_t want, uint32_t got) {
    fprintf(stderr,"%s n=%zu lane=%zu: expected %u, got %u\n",name,n,i,want,got);
    exit(1);
}
static size_t check(const char *name, const kernel f[4], unsigned char *a, unsigned char *b, unsigned char *o,
                    size_t lane, size_t n, int sentinel, int exhaustive) {
    const size_t bytes=n*16, lanes=bytes/lane;
    const uint32_t bound=UINT32_MAX>>(32-lane*8);
    const uint32_t edge[]={0,1,2,3,bound/2,bound/2+1,bound/2+2,bound-2,bound-1,bound};
    for (size_t i=0;i<lanes;++i) {
        const uint32_t x=exhaustive ? (uint32_t)(i>>8) : i<100 ? edge[i/10] : next();
        const uint32_t y=exhaustive ? (uint32_t)(i&255) : i<100 ? edge[i%10] : next();
        save(a+lane*i,x,lane); save(b+lane*i,y,lane);
    }
    for (unsigned arm=0;arm<3;++arm) {
        if (sentinel) o[bytes]=0xaf;
        f[arm](a,b,o,n);
        if (sentinel && o[bytes]!=0xaf) fail(name,n,lanes,0xaf,o[bytes]);
        for (size_t i=0;i<lanes;++i) {
            const uint64_t x=load(a+i*lane,lane), y=load(b+i*lane,lane);
            const uint32_t want=(uint32_t)((x+y+1)/2), got=load(o+i*lane,lane);
            if (got!=want) fail(name,n,i,want,got);
        }
    }
    return 3*lanes;
}
static uint64_t ns(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) abort();
    return (uint64_t)t.tv_sec * UINT64_C(1000000000) + (uint64_t)t.tv_nsec;
}
static double measure(kernel f, const void *a, const void *b, void *o, size_t n, size_t reps) {
    const uint64_t t=ns();
    for (size_t i=0;i<reps;++i) f(a,b,o,n);
    const uint64_t end=ns();
    sink += *(volatile unsigned char*)o;
    return (double)(end-t)/reps;
}
static void run(const char *name, kernel base, kernel patch, kernel llvm, size_t lane, size_t bench_n) {
    const size_t need=16*(bench_n>4096 ? bench_n : 4096)+64;
    struct guarded a=buffer(need),b=buffer(need),o=buffer(need);
    const kernel f[4]={base,patch,llvm,llvm};
    size_t count=0;
    if (lane==1) count+=check(name,f,a.start,b.start,o.start,lane,4096,1,1);
    const size_t points[]={0,1,2,3,7,8,9,15,16,17,31,32,33,63,64,65,127,128,129,255,256,257,1023,1024};
    for (size_t i=0;i<sizeof(points)/sizeof(*points);++i) {
        const size_t n=points[i], bytes=n*16;
        count+=check(name,f,a.end-bytes,b.end-bytes,o.end-bytes,lane,n,0,0);
        count+=check(name,f,a.start,b.start,o.start,lane,n,1,0);
        for (size_t shift=1;shift<16/lane;++shift)
            count+=check(name,f,a.start+shift*lane,b.start+16-shift*lane,o.start+shift*lane,lane,n,1,0);
    }
    fprintf(stderr,"%s: %zu scalar-oracle lane comparisons across 3 arms (guarded ends and offsets)\n",name,count);
    if (bench_n) {
        static const unsigned order[6][4]={{0,1,2,3},{3,2,1,0},{1,2,3,0},{0,3,2,1},{2,0,1,3},{3,1,0,2}};
        const size_t reps=4*1024*1024/(48*bench_n+128) + 20;
        for (size_t off=0;off<=1;++off) {
            unsigned char *p=a.start+off*lane, *q=b.start+off*lane, *r=o.start+off*lane;
            check(name,f,p,q,r,lane,bench_n,1,0);
            for (unsigned round=0;round<18;++round) {
                double t[4];
                for (unsigned i=0;i<4;++i) {
                    const unsigned k=order[round%6][i];
                    f[k](p,q,r,bench_n);
                    t[k]=measure(f[k],p,q,r,bench_n,reps);
                    for (unsigned j=1;j<9;++j) {
                        const double x=measure(f[k],p,q,r,bench_n,reps);
                        if (x<t[k]) t[k]=x;
                    }
                }
                printf("%s,%zu,%zu,%u,%u%u%u%u,%.3f,%.3f,%.3f,%.3f\n",name,bench_n,off,round,order[round%6][0],order[round%6][1],order[round%6][2],order[round%6][3],t[0],t[1],t[2],t[3]);
            }
        }
    }
    munmap(a.map,a.total); munmap(b.map,b.total); munmap(o.map,o.total);
}
int main(int argc, char **argv) {
    if (argc>2) return 2;
    size_t n=0;
    if (argc==2) {
        char *end;
        n=(size_t)strtol(argv[1],&end,10);
        if (*end || !n || n>1048576) return 2;
        puts("kernel,vectors,lane_offset,round,order,baseline_ns,patched_ns,llvm_ns,llvm_aa_ns");
    }
    run("avg_u8",base_avg_u8,patched_avg_u8,llvm_avg_u8,1,n);
    run("avg_u16",base_avg_u16,patched_avg_u16,llvm_avg_u16,2,n);
    run("avg_u32",base_avg_u32,patched_avg_u32,llvm_avg_u32,4,n);
    return 0;
}
