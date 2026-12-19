#define _GNU_SOURCE
#define _DARWIN_C_SOURCE
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define PROTO(arm) \
    void arm##_quarter32(const void*,void*,size_t); \
    void arm##_quarter64(const void*,void*,size_t); \
    void arm##_negative15_f32(const void*,void*,size_t); \
    void arm##_half64(const void*,void*,size_t); \
    void arm##_third32(const void*,void*,size_t); \
    void arm##_other32(const void*,void*,size_t,float);
PROTO(base)
PROTO(forge)
PROTO(llvm)

typedef void (*fn)(const void*,void*,size_t);
static fn parts[4][4] = {
    {base_quarter32, forge_quarter32, llvm_quarter32, llvm_quarter32},
    {base_quarter64, forge_quarter64, llvm_quarter64, llvm_quarter64},
    {base_negative15_f32, forge_negative15_f32, llvm_negative15_f32, llvm_negative15_f32},
    {base_half64, forge_half64, llvm_half64, llvm_half64},
};
static const unsigned frac[4]={23,52,23,52};
static const unsigned k[4]={2,2,15,1};
static uint64_t seed=UINT64_C(0x7941bcb5675cb219);
static uint64_t rng(void) {seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;}
static uint64_t low(unsigned n) { return (UINT64_C(1)<<n)-1; }
static uint64_t readbits(const unsigned char*p,unsigned width) {
    uint64_t x=0;memcpy(&x,p,width);return x;
}

static uint64_t ref(uint64_t bits,unsigned f,unsigned shift) {
    unsigned bias=f==23?127:1023;
    uint64_t sign=UINT64_C(1)<<(f==23?31:63);
    uint64_t abs=bits & (sign-1);
    uint64_t inf=(uint64_t)(2*bias+1)<<f;
    if(abs>=inf) return bits|(UINT64_C(1)<<(f-1));
    if(abs<((uint64_t)(bias-shift)<<f)) return bits;
    int e=(int)(abs>>f)-(int)bias;
    int n=(int)f-e-(int)shift;
    if(n<=0) return bits&sign;
    uint64_t sig=(abs&low(f))|(UINT64_C(1)<<f);
    uint64_t rem=sig&low((unsigned)n);
    if(!rem) return bits&sign;
    unsigned p=(unsigned)(63-__builtin_clzll(rem));
    unsigned ret_exp=(unsigned)(e-(int)f+(int)bias+(int)p);
    return (bits&sign)|((uint64_t)ret_exp<<f)|((rem<<(f-p))&low(f));
}

static int agrees(uint64_t got,uint64_t want,unsigned f) {
    const uint64_t mag=low(f==23?31:63);
    const uint64_t inf=(uint64_t)(f==23?255:2047)<<f;
    return (want&mag)>inf ? (got&mag)>inf && (got&(UINT64_C(1)<<(f-1)))!=0 : want==got;
}

static void check(const unsigned char* src,const unsigned char* dst,size_t n,unsigned kernel,unsigned arm) {
    unsigned f=frac[kernel],width=f==23?4:8;
    for(size_t i=0;i<n;i++) {
        uint64_t x=readbits(src+i*width,width);
        uint64_t got=readbits(dst+i*width,width);
        uint64_t want=ref(x,f,k[kernel]);
        if(!agrees(got,want,f)) {
            fprintf(stderr,"test %u arm %u n=%zu lane=%zu x=%llx want=%llx got=%llx\n",kernel,arm,n,i,(unsigned long long)x,(unsigned long long)want,(unsigned long long)got);
            exit(1);
        }
    }
}

static unsigned char *guard(void) {
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    unsigned char *p=mmap(NULL,4*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(p==MAP_FAILED||mprotect(p,page,PROT_NONE)||mprotect(p+3*page,page,PROT_NONE)) abort();
    return p+3*page;
}

static uint64_t fpcr_get(void) {
    uint64_t bits;
    __asm__ volatile("mrs %0, fpcr":"=r"(bits));
    return bits;
}

static void fpcr_set(uint64_t bits) {
    __asm__ volatile("msr fpcr, %0; isb"::"r"(bits):"memory");
}

static void correctness(void) {
    uint64_t save=fpcr_get();
    unsigned char *s=guard(),*d=guard();
    size_t calls=0;
    for(unsigned m=0;m<8;m++) {
        fpcr_set((uint64_t)(m&3u)<<22 | ((m&4u)?UINT64_C(1)<<24:0));
        for(unsigned c=0;c<4;c++) {
            const unsigned f=frac[c],width=f==23?4:8;
            const unsigned bias=f==23?127:1023;
            const uint64_t sign=UINT64_C(1)<<(f==23?31:63);
            const uint64_t inf=(uint64_t)(2*bias+1)<<f;
            const uint64_t d1=(uint64_t)(bias-k[c])<<f;
            const uint64_t lim=(uint64_t)(bias+f-k[c])<<f;
            const uint64_t edge[]={0,1,low(f),(UINT64_C(1)<<f),d1-1,d1,d1+1,d1+(UINT64_C(1)<<(f-1)),
                lim-1,lim,lim+1,inf-1,inf,inf+1,inf+(UINT64_C(1)<<(f-1)),inf+low(f),2*sign-1};
            for(size_t n=0;n<=4096/width;n++) {
                unsigned char *src=s-n*width,*dst=d-n*width;
                for(size_t i=0;i<n;i++) {
                    uint64_t bits=(i&1u)?rng():edge[(i/2+n)%(sizeof(edge)/sizeof(*edge))];
                    if(rng()&1) bits|=sign;
                    memcpy(src+i*width,&bits,width);
                }
                for(unsigned arm=0;arm<4;arm++) {
                    if(arm!=1 && (m!=0 || arm==3)) continue;
                    memset(dst-8,0x5b,n*width+8);
                    parts[c][arm](src,dst,n);
                    check(src,dst,n,c,arm);
                    for(size_t i=1;i<=8;i++) if(dst[-(ptrdiff_t)i]!=0x5b) abort();
                    calls++;
                }
            }
        }
    }
    fpcr_set(save);

    // Raw pointers may overlap. A store into later source elements must
    // be visible to those scalar iterations, not moved behind a vector load.
    for(size_t n=1;n<=128;n++) {
        float before[160],want[160],actual[160];
        for(size_t i=0;i<160;i++) { uint32_t w=(uint32_t)rng();memcpy(before+i,&w,4); }
        for(size_t offset=0;offset<8;offset++) {
            memcpy(actual,before,sizeof(before));memcpy(want,before,sizeof(before));
            for(size_t i=0;i<n;i++) {
                uint64_t x=readbits((const unsigned char*)(want+i),4);
                uint32_t r=(uint32_t)ref(x,23,2);memcpy(want+i+offset,&r,4);
            }
            forge_quarter32(actual,actual+offset,n);
            for(size_t j=0;j<160;j++) {
                uint32_t x,y;memcpy(&x,want+j,4);memcpy(&y,actual+j,4);
                if((j>=offset&&j<offset+n)?!agrees(y,x,23):x!=y) abort();
            }
            calls++;
        }
    }
    float a[]={7.25f,-8.25f,-0.0f,0.0f,0.25f,99999.25f}, b[6],result[6];
    llvm_third32(a,b,6);forge_third32(a,result,6);
    if(memcmp(b,result,sizeof(b))) abort();
    llvm_other32(a,b,6,0.3f);forge_other32(a,result,6,0.3f);
    if(memcmp(b,result,sizeof(b))) abort();
    fprintf(stderr,"PASS: %zu native oracle comparisons; guard pages, overlap, eight FPCR rounding/FZ configurations and fallback checks\n",calls+2);
}

static uint64_t ticks(clockid_t c) {
    struct timespec t; if(clock_gettime(c,&t)) abort();
    return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;
}

int main(int argc,char **argv) {
    if(argc==2&&!strcmp(argv[1],"--check")) { correctness();return 0; }
    static float x32[1048576+8] __attribute__((aligned(64)));
    static double x64[1048576+8] __attribute__((aligned(64)));
    static double out[1048576+8] __attribute__((aligned(64)));
    for(size_t j=0;j<1048576+8;j++) {
        int v=(int)(rng()%2000000)-1000000;
        x32[j]=(float)v/65536.0f;
        x64[j]=(double)v/65536.0;
    }
    const char *seed_text=getenv("BENCH_SEED");
    if(seed_text) { seed=strtoull(seed_text,NULL,0); if(!seed) abort(); }
    static const size_t sizes[]={4096,65536,64,8,1048576};
    const char *only=getenv("FOCUS_SIZE");
    size_t focus=only?(size_t)strtoull(only,NULL,10):0;
    puts("type,size,offset,round,position,arm,wall_ns,cpu_ns");
    for(size_t s=0;s<sizeof(sizes)/sizeof(*sizes);s++) for(unsigned ty=0;ty<2;ty++) for(unsigned off=0;off<2;off++) {
        size_t len=sizes[s];
        if(focus&&len!=focus) continue;
        unsigned width=ty?8:4;
        const unsigned char*src=ty?(const unsigned char*)(x64+off):(const unsigned char*)(x32+off);
        unsigned char*dst=(unsigned char*)out+off*width;
        for(unsigned arm=0;arm<4;arm++) {parts[ty][arm](src,dst,len);check(src,dst,len,ty,arm);}
        size_t reps=1+(1024u*256u)/len;
        if(reps<4) reps=4;
        if(reps>12000) reps=12000;
        for(unsigned round=0;round<24;round++) {
            unsigned order[]={0,1,2,3};
            for(unsigned j=3;j>0;j--) {unsigned at=(unsigned)(rng()%(j+1)),v=order[at];order[at]=order[j];order[j]=v;}
            for(unsigned pos=0;pos<4;pos++) {
                unsigned a=order[pos];
                fn f=parts[ty][a];
                for(unsigned w=0;w<3;w++) f(src,dst,len);
                uint64_t ws=ticks(CLOCK_MONOTONIC_RAW),cs=ticks(CLOCK_THREAD_CPUTIME_ID);
                for(size_t j=0;j<reps;j++) f(src,dst,len);
                uint64_t ce=ticks(CLOCK_THREAD_CPUTIME_ID),we=ticks(CLOCK_MONOTONIC_RAW);
                printf("%s,%zu,%u,%u,%u,%u,%.4f,%.4f\n",ty?"f64":"f32",len,off,round,pos,a,(double)(we-ws)/reps,(double)(ce-cs)/reps);
            }
        }
    }
}
