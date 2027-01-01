/* Reading the games' GFF files on the host: a file whole, and a chunk of it by kind and number. */
#ifndef GFF_READ_H
#define GFF_READ_H
#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* A file named by dos_host_path, read whole (SDL_free it). Not SDL_LoadFile: the folders come
 * from the command line, which on Windows is in the system's code page as the game's own file
 * calls (open, fopen) take it, while SDL reads a name as UTF-8. A mod folder whose path has a
 * letter outside ASCII (a user name's) was then found by the game and not by this file: the
 * sequel's shop fell back to its stock window (Daaki's merchant, 6 December). */
static inline uint8_t *host_load(const char *path,size_t *length)
{
    FILE *f=fopen(path,"rb");
    if(!f) return NULL;
    uint8_t *data=NULL;
    long n=-1;
    if(!fseek(f,0,SEEK_END) && (n=ftell(f))>=0 && !fseek(f,0,SEEK_SET) &&
       (data=SDL_malloc((size_t)n+1)) && fread(data,1,(size_t)n,f)!=(size_t)n){
        SDL_free(data); data=NULL;
    }
    fclose(f);
    if(data){ data[n]=0; *length=(size_t)n; }
    return data;
}

typedef struct {const uint8_t *data; size_t n;} Bytes;
static inline unsigned u16(const uint8_t *p) {return p[0] | (unsigned)p[1]<<8;}
static inline uint32_t u32(const uint8_t *p) {return u16(p) | (uint32_t)u16(p+2)<<16;}
static inline Bytes slice(Bytes b,size_t at,size_t n)
{
    if (!b.data || at>b.n || n>b.n-at) return (Bytes){0};
    return (Bytes){b.data+at,n};
}
static inline Bytes take(Bytes *b,size_t n)
{
    Bytes v=slice(*b,0,n);
    if(v.data){b->data+=n;b->n-=n;}
    return v;
}
static inline Bytes entry(Bytes file,const char *type,unsigned id,int allow_ranges);
/* Where the file's index says a chunk is: the 8 bytes with its place and its length (the Loader changes them while the game runs). */
static inline Bytes entry_record(Bytes file,const char *type,unsigned id,int allow_ranges)
{
    if(file.n<16 || memcmp(file.data,"GFFI",4)) return (Bytes){0};
    size_t at=u32(file.data+12);
    if(at>file.n || file.n-at<10) return (Bytes){0};
    Bytes dir=slice(file,at+8,file.n-at-8);
    unsigned types=u16(take(&dir,2).data);
    for(unsigned i=0;i<types;i++){
        Bytes h=take(&dir,8);
        if(!h.data) break;
        int match=!memcmp(h.data,type,4);
        unsigned count=u32(h.data+4);
        if(count>>31){
            Bytes range=take(&dir,12);
            if(!range.data) break;
            unsigned runs=u32(range.data+8);
            size_t pos=0;
            for(unsigned j=0;j<runs;j++){
                Bytes r=take(&dir,8);
                if(!r.data) return (Bytes){0};
                unsigned first=u32(r.data),n=u32(r.data+4);
                if(n>file.n/8 || pos>file.n/8-n) return (Bytes){0};
                if(match && allow_ranges && id>=first && id-first<n){
                    Bytes index=entry(file,"GFFI",u32(range.data+4),0);
                    return slice(index,4+8*(pos+id-first),8);
                }
                pos+=n;
            }
        } else for(unsigned j=0;j<count;j++){
            Bytes r=take(&dir,12);
            if(!r.data) return (Bytes){0};
            if(match && u32(r.data)==id) return slice(r,4,8);
        }
    }
    return (Bytes){0};
}
static inline Bytes entry(Bytes file,const char *type,unsigned id,int allow_ranges)
{
    Bytes record=entry_record(file,type,id,allow_ranges);
    return record.data ? slice(file,u32(record.data),u32(record.data+4)) : (Bytes){0};
}
#endif
