//  logbench: one-event commits, lmdb against append-only files.
//  usage: logbench <empty dir> [event bytes=300] [commits=300] [preload=200000]
//
#if defined(__linux__) && !defined(_GNU_SOURCE)
#  define _GNU_SOURCE   //  fallocate()
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "lmdb.h"
#ifdef _WIN32
#  include <windows.h>
#  include <io.h>
#  define SYNC(f)  _commit(f)
#  define SYNCN    "_commit (FlushFileBuffers)"
#  define MKDIR(p) mkdir(p)
#  define OBIN     O_BINARY
static double now(void){LARGE_INTEGER f,c;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&c);return (double)c.QuadPart*1e6/(double)f.QuadPart;}
static long pw(int f,const void*b,size_t n,long long o){_lseeki64(f,o,SEEK_SET);return write(f,b,(unsigned)n);}
#else
#  include <time.h>
#  if defined(__sun)
#    include <procfs.h>
#  endif
#  if defined(__APPLE__)
#    define SYNC(f) fcntl(f, F_FULLFSYNC)
#    define SYNCN   "F_FULLFSYNC"
#  else
#    define SYNC(f) fdatasync(f)
#    define SYNCN   "fdatasync"
#  endif
#  define MKDIR(p) mkdir(p, 0700)
#  define OBIN     0
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static long pw(int f,const void*b,size_t n,long long o){return pwrite(f,b,n,o);}
#endif
//  space allocated to a file and not written, and the file's size set past it.
//  returns 0, an errno, or -1 where no call does it. linux: fallocate() itself,
//  since glibc's posix_fallocate() writes zeros where the filesystem has no
//  support, which is the preallocated case again.
#if defined(_WIN32)
#  define FALN "none"
static int fal(int f,long long n){return -1;}
#elif defined(__linux__)
#  define FALN "fallocate"
static int fal(int f,long long n){return fallocate(f,0,0,n)?errno:0;}
#elif defined(__APPLE__)
#  define FALN "F_PREALLOCATE, ftruncate"
static int fal(int f,long long n){fstore_t s={F_ALLOCATEALL,F_PEOFPOSMODE,0,n,0};
  if(fcntl(f,F_PREALLOCATE,&s)<0)return errno;return ftruncate(f,n)?errno:0;}
#else
#  define FALN "posix_fallocate"
static int fal(int f,long long n){return posix_fallocate(f,0,n);}
#endif
//  illumos: /proc/self/usage has no per-process count of bytes written to disk.
//  pr_ioch is the bytes passed to read and write calls (the timed loops make
//  no read calls: lmdb reads through its map, and reading the counter itself
//  adds a byte or two per commit). pr_oublk stays 0 on zfs, so it isn't shown.
//  linux: bytes written, from /proc/self/io. wchar and syscw are what the write
//  calls passed; write_bytes is what the kernel charged the process for pages
//  dirtied (whole pages, the file's data only: not the journal or metadata).
struct io{unsigned long long wc,sw,wb;int ok;};static struct io io0;
static struct io ioget(void){struct io x={0,0,0,0};
#ifdef __linux__
  FILE*f=fopen("/proc/self/io","r");char l[128];int n=0;if(!f)return x;
  while(fgets(l,sizeof l,f)){n+=sscanf(l,"wchar: %llu",&x.wc)==1;n+=sscanf(l,"syscw: %llu",&x.sw)==1;n+=sscanf(l,"write_bytes: %llu",&x.wb)==1;}
  fclose(f);x.ok=(3==n);
#elif defined(__sun)
  prusage_t u;int f=open("/proc/self/usage",O_RDONLY);if(f<0)return x;
  if(read(f,&u,sizeof u)==(long)sizeof u){x.wc=u.pr_ioch;x.ok=1;}close(f);
#endif
  return x;}
#define IO0() (fflush(stdout),io0=ioget())
static int cmp(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;return x<y?-1:x>y;}
static void rep(const char*s,double*d,int n,const char*note){struct io x=ioget();qsort(d,n,sizeof*d,cmp);
  printf("%-44s p50 %8.0f  p90 %8.0f  p99 %8.0f us  %s\n",s,d[n/2],d[n*9/10],d[n*99/100],note);
#if defined(__sun)
  if(x.ok&&io0.ok)printf("%-44s per commit: about %.0f B in write calls (pr_ioch)\n","",
    (double)(x.wc-io0.wc)/n);
#else
  if(x.ok&&io0.ok)printf("%-44s per commit: %.0f B in %.1f write calls, %.0f B charged (write_bytes)\n","",
    (double)(x.wc-io0.wc)/n,(double)(x.sw-io0.sw)/n,(double)(x.wb-io0.wb)/n);
#endif
  fflush(stdout);}
//  the bytes written must not compress: a filesystem that compresses (zfs,
//  btrfs) stores a block of zeros as a hole. -DLOGBENCH_ZERO writes zeros.
static void fill(char*b,size_t n){
#ifndef LOGBENCH_ZERO
  unsigned long long s=0x9e3779b97f4a7c15ULL;for(size_t i=0;i<n;i++){s^=s<<13;s^=s>>7;s^=s<<17;b[i]=(char)(s>>32);}
#endif
}
#define E(x) do{int r=(x);if(r){fprintf(stderr,"%s: %s\n",#x,mdb_strerror(r));exit(1);}}while(0)
int main(int c,char**v){
  if(c<2){fprintf(stderr,"usage: logbench <empty dir> [event bytes] [commits] [preload]\n");return 1;}
  size_t sz=c>2?atoi(v[2]):300;int N=c>3?atoi(v[3]):300,pre=c>4?atoi(v[4]):200000;
  char*buf=calloc(1,sz+16),p[4096],hed[4096]={0};double*d=malloc(N*sizeof*d);
  fill(buf,sz+16);fill(hed,sizeof hed);
  printf("event %zu B, %d commits, sync = %s\n",sz,N,SYNCN);
  { //  lmdb, as vere uses it: one put per txn, default sync flags
    MDB_env*e;MDB_txn*t;MDB_dbi db;MDB_stat st;MDB_envinfo a,b;unsigned long long key=1;
    snprintf(p,sizeof p,"%s/lmdb",v[1]);MKDIR(p);
    E(mdb_env_create(&e));E(mdb_env_set_maxdbs(e,4));E(mdb_env_set_mapsize(e,1ULL<<32));E(mdb_env_open(e,p,0,0664));
    E(mdb_env_set_flags(e,MDB_NOSYNC,1));
    for(int i=0;i<pre;){E(mdb_txn_begin(e,0,0,&t));E(mdb_dbi_open(t,"EVENTS",MDB_CREATE|MDB_INTEGERKEY,&db));
      for(int j=0;j<1000&&i<pre;j++,i++){MDB_val k={8,&key},val={sz,buf};E(mdb_put(t,db,&k,&val,MDB_NOOVERWRITE));key++;}
      E(mdb_txn_commit(t));}
    E(mdb_env_set_flags(e,MDB_NOSYNC,0));E(mdb_env_sync(e,1));
    IO0();for(int i=0;i<N;i++){double s=now();E(mdb_txn_begin(e,0,0,&t));E(mdb_dbi_open(t,"EVENTS",MDB_CREATE|MDB_INTEGERKEY,&db));
      MDB_val k={8,&key},val={sz,buf};E(mdb_put(t,db,&k,&val,MDB_NOOVERWRITE));key++;E(mdb_txn_commit(t));d[i]=now()-s;}
    E(mdb_env_stat(e,&st));snprintf(p,sizeof p,"page %u B",st.ms_psize);rep("lmdb, one event per commit",d,N,p);
    //  the same with the meta page not synced: shows the cost of lmdb's second sync
    E(mdb_env_set_flags(e,MDB_NOMETASYNC,1));
    IO0();for(int i=0;i<N;i++){double s=now();E(mdb_txn_begin(e,0,0,&t));E(mdb_dbi_open(t,"EVENTS",MDB_CREATE|MDB_INTEGERKEY,&db));
      MDB_val k={8,&key},val={sz,buf};E(mdb_put(t,db,&k,&val,MDB_NOOVERWRITE));key++;E(mdb_txn_commit(t));d[i]=now()-s;}
    rep("lmdb, meta page not synced (not durable)",d,N,"");
    mdb_env_close(e);
  }
  { //  append, one sync
    snprintf(p,sizeof p,"%s/append.log",v[1]);int f=open(p,O_CREAT|O_RDWR|OBIN,0600);long long o=0;
    IO0();for(int i=0;i<N;i++){double s=now();pw(f,buf,sz+16,o);o+=sz+16;SYNC(f);d[i]=now()-s;}
    rep("append, one sync",d,N,"");close(f);
  }
  { //  append into space already written (no file growth), one sync
    snprintf(p,sizeof p,"%s/prealloc.log",v[1]);int f=open(p,O_CREAT|O_RDWR|OBIN,0600);long long o=0,tot=(long long)(sz+16)*N;
    char*z=calloc(1,1<<20);fill(z,1<<20);for(long long w=0;w<tot;w+=1<<20)pw(f,z,1<<20,w);SYNC(f);
    IO0();for(int i=0;i<N;i++){double s=now();pw(f,buf,sz+16,o);o+=sz+16;SYNC(f);d[i]=now()-s;}
    rep("append into preallocated space, one sync",d,N,"");close(f);
  }
  { //  append into space allocated and never written (no file growth), one sync
    const char*n="append into fallocated space, one sync";
    snprintf(p,sizeof p,"%s/falloc.log",v[1]);int f=open(p,O_CREAT|O_RDWR|OBIN,0600);long long o=0,tot=(long long)(sz+16)*N;
    int r=fal(f,tot);
    if(r){printf("%-44s skipped: %s\n",n,r<0?"no call for it on this system":strerror(r));fflush(stdout);}
    else{SYNC(f);
      IO0();for(int i=0;i<N;i++){double s=now();pw(f,buf,sz+16,o);o+=sz+16;SYNC(f);d[i]=now()-s;}
      rep(n,d,N,FALN);}
    close(f);
  }
  { //  append plus a header slot, one sync (the shape of pr 936)
    snprintf(p,sizeof p,"%s/header.log",v[1]);int f=open(p,O_CREAT|O_RDWR|OBIN,0600);long long o=8192;
    IO0();for(int i=0;i<N;i++){double s=now();pw(f,buf,sz+16,o);o+=sz+16;pw(f,hed,4096,(i&1)*4096);SYNC(f);d[i]=now()-s;}
    rep("append + header slot, one sync",d,N,"");close(f);
  }
  { //  append, sync, header, sync (two syncs, as lmdb orders its commit)
    snprintf(p,sizeof p,"%s/twosync.log",v[1]);int f=open(p,O_CREAT|O_RDWR|OBIN,0600);long long o=8192;
    IO0();for(int i=0;i<N;i++){double s=now();pw(f,buf,sz+16,o);o+=sz+16;SYNC(f);pw(f,hed,4096,(i&1)*4096);SYNC(f);d[i]=now()-s;}
    rep("append, sync, header, sync",d,N,"");close(f);
  }
  return 0;}
