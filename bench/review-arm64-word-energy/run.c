#define _DEFAULT_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

typedef uint64_t (*kernel)(const int16_t *, size_t, uint64_t);
extern uint64_t main_energy(const int16_t *,size_t,uint64_t);
extern uint64_t llvm_energy(const int16_t *,size_t,uint64_t);
extern uint64_t forge_energy(const int16_t *,size_t,uint64_t);

static uint64_t state=0x9ad3e502fbb1d724ULL;
static uint64_t next_u64(void) {
    state ^= state<<13; state ^= state>>7; return state ^= state<<17;
}
static volatile uint64_t sink;
static const kernel fn[]={main_energy,llvm_energy,forge_energy};
static uint64_t oracle(const int16_t *p,size_t n) {
    uint64_t s=0;
    for(size_t j=0;j<n;++j) {
        int64_t a=p[j];
        s+=(uint64_t)(a*a);
    }
    return s;
}
static size_t check(const int16_t *p,size_t n) {
    uint64_t ref=oracle(p,n);
    const uint64_t seeds[]={0,1,UINT64_MAX,UINT64_MAX-0x3fffffffu,1ull<<63,next_u64()};
    for(size_t s=0;s<sizeof(seeds)/sizeof(*seeds);++s)
        for(size_t j=0;j<sizeof(fn)/sizeof(*fn);++j) {
            uint64_t got=fn[j](p,n,seeds[s]);
            if(got!=ref+seeds[s]) {
                fprintf(stderr,"mismatch compiler=%zu n=%zu seed=0x%llx\n",j,n,(unsigned long long)seeds[s]);
                abort();
            }
        }
    return sizeof(seeds)/sizeof(*seeds);
}
static void validate(void) {
    size_t page=(size_t)sysconf(_SC_PAGESIZE), n=page/sizeof(int16_t), total=0;
    assert(n>512);
    char *mem=mmap(NULL,page*3,PROT_NONE,MAP_PRIVATE|MAP_ANON,-1,0);
    assert(mem!=MAP_FAILED);
    int16_t *p=(int16_t *)(mem+page);
    assert(mprotect(p,page,PROT_READ|PROT_WRITE)==0);
    for(int mode=0;mode<5;++mode) {
        for(size_t i=0;i<n;++i) {
            switch(mode) {
                case 0: p[i]=INT16_MIN; break;
                case 1: p[i]=INT16_MAX; break;
                case 2: p[i]=i%2 ? INT16_MAX : INT16_MIN; break;
                case 3: p[i]=0; break;
                default: p[i]=(int16_t)next_u64(); break;
            }
        }
        for(size_t len=0;len<=193;++len) {
            total+=check(p+n-len,len);
            for(size_t offset=0;offset<16;++offset) total+=check(p+offset,len);
        }
        for(size_t len=n-63;len<=n;++len) {
            total+=check(p,len);
            total+=check(p+n-len,len);
        }
    }
    munmap(mem,page*3);
    fprintf(stderr,"%zu guarded oracle comparisons per compiler variant\n",total);
}
static uint64_t ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;
}
static double measure(kernel k,const int16_t *p,size_t n,int turns,int ring) {
    uint64_t s=0;
    for(int i=0;i<32;++i) s+=k(p,n,(uint64_t)i);
    uint64_t start=ns();
    for(int i=0;i<turns;++i) s+=k(p+(i%ring)*n,n,(uint64_t)i);
    uint64_t end=ns();
    sink=s;
    return (double)(end-start)/turns;
}
int main(int argc,char **argv) {
    if(argc!=2 || strcmp(argv[1],"bench")!=0) { validate(); return 0; }
    const size_t sizes[]={8,33,64,127,256,1024,4096,4099,16384,65536,262144,1048576};
    static const int order[][3]={{0,1,2},{2,1,0},{0,2,1},{1,2,0},{1,0,2},{2,0,1}};
    const size_t words=16*1048576;
    int16_t *p=malloc(words*sizeof(*p));
    assert(p);
    for(size_t i=0;i<words;++i) p[i]=(int16_t)next_u64();
    puts("elements,buffers,round,order,main_ns,llvm_ns,patched_ns");
    for(size_t j=0;j<sizeof(sizes)/sizeof(*sizes);++j) {
        size_t n=sizes[j];
        for(int ring=1;ring<=16;ring*=16) {
            int turns=(int)((8*1024*1024)/(n*sizeof(*p)+32));
            if(turns<64) turns=64;
            for(int r=0;r<18;++r) {
                const int *perm=order[r%6];
                double got[3];
                for(int q=0;q<3;++q) got[perm[q]]=measure(fn[perm[q]],p,n,turns,ring);
                printf("%zu,%d,%d,%d%d%d,%.3f,%.3f,%.3f\n",n,ring,r,perm[0],perm[1],perm[2],got[0],got[1],got[2]);
            }
        }
    }
    free(p);
}
