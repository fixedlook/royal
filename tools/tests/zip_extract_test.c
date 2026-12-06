#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include "asset_pack.h"

static uint32_t rd16(const unsigned char*p){return p[0]|(p[1]<<8);}
static uint32_t rd32(const unsigned char*p){return p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24);}
static int is_pe(const unsigned char*d,size_t n){return n>0x40&&d[0]=='M'&&d[1]=='Z';}

static int inflate_raw(const unsigned char*src,size_t sl,unsigned char*dst,size_t*dl){
    unsigned char*w=malloc(sl+6); if(!w)return 0;
    w[0]=0x78; uint32_t f=0; while((((uint32_t)w[0]<<8)|f)%31u)f++; w[1]=(unsigned char)f;
    memcpy(w+2,src,sl); memset(w+2+sl,0,4);
    unsigned long out=*dl; int rc=inflate_zlib(w,(unsigned long)(sl+6),dst,&out);
    free(w); if(rc)return 0; *dl=out; return 1;
}

/* verbatim logic of zip_extract_exe */
static int zip_extract_exe(const char*zp,const char*op,char*why,size_t wc){
    FILE*f=fopen(zp,"rb"); if(!f){snprintf(why,wc,"open");return 0;}
    fseek(f,0,SEEK_END); long fs=ftell(f); fseek(f,0,SEEK_SET);
    unsigned char*zip=malloc(fs); size_t got=fread(zip,1,fs,f); fclose(f);
    if(got!=(size_t)fs){free(zip);snprintf(why,wc,"truncated");return 0;}
    if(is_pe(zip,fs)){FILE*o=fopen(op,"wb");int ok=o&&fwrite(zip,1,fs,o)==(size_t)fs;if(o)fclose(o);free(zip);return ok;}
    size_t pos=0;
    while(pos+30<=(size_t)fs){
        const unsigned char*h=zip+pos;
        if(rd32(h)!=0x04034b50u)break;
        uint32_t method=rd16(h+8), csize=rd32(h+18), usize=rd32(h+22), nlen=rd16(h+26), elen=rd16(h+28);
        size_t data=pos+30+nlen+elen;
        if((rd16(h+6)&8)&&!csize){snprintf(why,wc,"descriptor");free(zip);return 0;}
        if(data+csize>(size_t)fs||usize>64u*1024u*1024u){snprintf(why,wc,"corrupt");free(zip);return 0;}
        const char*name=(const char*)(h+30);
        int nx = nlen>=4 && name[nlen-4]=='.' && tolower(name[nlen-3])=='e' && tolower(name[nlen-2])=='x' && tolower(name[nlen-1])=='e';
        if(nx){
            unsigned char*out=malloc(usize?usize:1); int ok=0;
            if(method==0){ if(usize==csize){memcpy(out,zip+data,usize);ok=1;} }
            else if(method==8){ size_t ol=usize; ok=inflate_raw(zip+data,csize,out,&ol)&&ol==usize; }
            if(ok&&!is_pe(out,usize))ok=0;
            if(ok){FILE*o=fopen(op,"wb");ok=o&&fwrite(out,1,usize,o)==usize;if(o)fclose(o);}
            else snprintf(why,wc,"not usable");
            free(out);free(zip);return ok;
        }
        pos=data+csize;
    }
    free(zip);snprintf(why,wc,"no exe");return 0;
}

int main(int argc, char **argv){
    int failures = 0;
    char why[96]="";
    if (argc < 3) { printf("usage: %s <zip> <reference-exe>\n", argv[0]); return 2; }
    /* 1: real release zip */
    int r=zip_extract_exe(argv[1], "/tmp/out_exe.bin", why, sizeof why);
    printf("zip  -> rc=%d why='%s'\n",r,why);
    if (!r) { printf("FAIL: release archive did not extract\n"); failures++; }
    if(r){
        FILE*a=fopen("/tmp/out_exe.bin","rb");FILE*b=fopen(argv[2],"rb");
        fseek(a,0,SEEK_END);long la=ftell(a);fseek(a,0,SEEK_SET);
        fseek(b,0,SEEK_END);long lb=ftell(b);fseek(b,0,SEEK_SET);
        unsigned char*A=malloc(la),*B=malloc(lb);fread(A,1,la,a);fread(B,1,lb,b);fclose(a);fclose(b);
        int same = (la==lb&&!memcmp(A,B,la));
        printf("       extracted %ld bytes, identical=%s\n",la,same?"YES":"NO");
        if (!same) { printf("FAIL: extracted bytes differ from the original\n"); failures++; }
    }
    /* 2: bare exe accepted */
    r=zip_extract_exe(argv[2], "/tmp/out2.bin", why, sizeof why);
    printf("bare -> rc=%d why='%s'\n",r,why);
    if (!r) { printf("FAIL: bare exe was rejected\n"); failures++; }
    /* 3: garbage rejected */
    FILE*g=fopen("/tmp/garbage.bin","wb");fwrite("not a zip or exe at all........",1,32,g);fclose(g);
    r=zip_extract_exe("/tmp/garbage.bin","/tmp/out3.bin",why,sizeof why);
    printf("junk -> rc=%d why='%s'\n",r,why);
    if (r != 0) { printf("FAIL: junk archive was accepted\n"); failures++; }
    printf(failures ? "\nzip extract FAILED\n" : "\nzip extract ok\n");
    return failures ? 1 : 0;
}
