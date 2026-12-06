/* SPDX-License-Identifier: GPL-3.0-only
 * Bounded ZIP installer. Extract into a sibling, validate, then atomically swap.
 * No shell commands, archive paths outside the selected pak, or ROM edits. */
#include "update_install.h"
#include <openssl/evp.h>
#include <zlib.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <dirent.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#define MAX_ZIP (64u<<20)
#define MAX_TOTAL (180u<<20)
static unsigned u16(const unsigned char*p){return p[0]|p[1]<<8;}
static uint32_t u32(const unsigned char*p){return p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24;}
int ota_sha256_file(const char *file,char out[65]){
 FILE*f=fopen(file,"rb");if(!f)return -1;EVP_MD_CTX*c=EVP_MD_CTX_new();unsigned char b[32768],digest[32];unsigned n=0;int ok=c&&EVP_DigestInit_ex(c,EVP_sha256(),NULL)==1;
 size_t got;while(ok&&(got=fread(b,1,sizeof b,f)))ok=EVP_DigestUpdate(c,b,got)==1;
 if(ferror(f))ok=0;fclose(f);if(ok)ok=EVP_DigestFinal_ex(c,digest,&n)==1&&n==32;EVP_MD_CTX_free(c);
 if(!ok)return -1;for(unsigned i=0;i<n;i++)sprintf(out+i*2,"%02x",digest[i]);out[64]=0;return 0;
}
static int safe(const char*s){
 if(!*s||*s=='/'||strchr(s,'\\')||strchr(s,':')||strlen(s)>700)return 0;
 for(const char*p=s;*p;){const char*q=strchr(p,'/');size_t n=q?(size_t)(q-p):strlen(p);if(!n||(n==1&&p[0]=='.')||(n==2&&p[0]=='.'&&p[1]=='.'))return 0;for(size_t i=0;i<n;i++)if((unsigned char)p[i]<32)return 0;if(!q)break;p=q+1;}return 1;
}
static int mkdirs(char*p){for(char*q=p+1;*q;q++)if(*q=='/'){*q=0;int e=mkdir(p,0755);*q='/';if(e&&errno!=EEXIST)return -1;}return 0;}
static int remove_tree(const char*path){
 struct stat st;if(lstat(path,&st))return errno==ENOENT?0:-1;
 if(!S_ISDIR(st.st_mode))return unlink(path);
 DIR*d=opendir(path);if(!d)return -1;struct dirent*e;int ok=0;
 while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;char p[PATH_MAX];if(snprintf(p,sizeof p,"%s/%s",path,e->d_name)>=(int)sizeof p||remove_tree(p)){ok=-1;break;}}closedir(d);return ok?ok:rmdir(path);
}
static int read_at(FILE*f,long off,void*b,size_t n){return fseek(f,off,SEEK_SET)||fread(b,1,n,f)!=n?-1:0;}
static int extract(FILE*f,uint32_t offset,unsigned flags,unsigned method,uint32_t compressed,uint32_t size,uint32_t crc,const char*name,const char*dst,int mode){
 unsigned char hdr[30];if(read_at(f,offset,hdr,30)||u32(hdr)!=0x04034b50||u16(hdr+8)!=method||u16(hdr+6)!=flags)return -1;
 unsigned nl=u16(hdr+26),el=u16(hdr+28);if(nl!=strlen(name))return -1;
 char filename[704];if(nl>=sizeof filename||fread(filename,1,nl,f)!=nl||memcmp(filename,name,nl))return -1;
 if(!(flags&8)&&(u32(hdr+14)!=crc||u32(hdr+18)!=compressed||u32(hdr+22)!=size))return -1;
 if(fseek(f,el,SEEK_CUR))return -1;
 char path[PATH_MAX];if(snprintf(path,sizeof path,"%s",dst)>=(int)sizeof path||mkdirs(path))return -1;
 FILE*out=fopen(path,"wbx");if(!out)return -1;
 unsigned char in[32768],buf[32768];uint32_t remaining=compressed,written=0;uLong checksum=crc32(0,NULL,0);int ok=1,ended=0;z_stream z={0};
 if(method==8&&inflateInit2(&z,-MAX_WBITS)!=Z_OK)ok=0;
 while(ok&&remaining){unsigned n=remaining>sizeof in?sizeof in:remaining;if(fread(in,1,n,f)!=n){ok=0;break;}remaining-=n;
  if(method==0){if(n>size-written||fwrite(in,1,n,out)!=n){ok=0;break;}written+=n;checksum=crc32(checksum,in,n);}
  else{z.next_in=in;z.avail_in=n;do{z.next_out=buf;z.avail_out=sizeof buf;int rc=inflate(&z,Z_NO_FLUSH);unsigned got=sizeof buf-z.avail_out;
    if((rc!=Z_OK&&rc!=Z_STREAM_END)||got>size-written||fwrite(buf,1,got,out)!=got){ok=0;break;}written+=got;checksum=crc32(checksum,buf,got);
    if(rc==Z_STREAM_END){ended=1;if(z.avail_in||remaining)ok=0;break;}
   }while(z.avail_in||z.avail_out==0);if(ended)break;}
 }
 if(method==8){if(!ended)ok=0;inflateEnd(&z);}if(written!=size||checksum!=crc)ok=0;
 if(fflush(out)||fsync(fileno(out)))ok=0;if(fclose(out))ok=0;
 if(!ok){unlink(path);return -1;}return chmod(path,mode);
}
int ota_install(const char*live_arg,const char*archive,const char*sha,const char*rom){
 int result=1,lock=-1;FILE*f=NULL;unsigned char*tail=NULL;char live[PATH_MAX],parent[PATH_MAX],stage[PATH_MAX],backup[PATH_MAX],p[PATH_MAX],digest[65];stage[0]=0;
 if(strcmp(rom,"stock")&&strcmp(rom,"nxredux")&&strcmp(rom,"nextui"))goto done;
 if(strlen(sha)!=64||ota_sha256_file(archive,digest)||strcmp(sha,digest)){fprintf(stderr,"OTA: SHA-256 mismatch\n");goto done;}
 if(!realpath(live_arg,live))goto done;snprintf(parent,sizeof parent,"%s",live);char*slash=strrchr(parent,'/');if(!slash||!strcmp(parent,"/"))goto done;*slash=0;
 if(strlen(parent)>PATH_MAX-128)goto done;
 const char*expected=!strcmp(rom,"stock")?"Nxt_Retro_Desk":"NXT Retro Desk.pak";if(strcmp(strrchr(live,'/')+1,expected))goto done;
 snprintf(p,sizeof p,"%s/.nxt-desk-update.lock",parent);lock=open(p,O_CREAT|O_RDWR,0600);if(lock<0||flock(lock,LOCK_EX|LOCK_NB))goto done;
 snprintf(stage,sizeof stage,"%s/.nxt-desk-stage-%ld",parent,(long)getpid());if(mkdir(stage,0755))goto done;
 snprintf(backup,sizeof backup,"%s/.nxt-desk-backup-%s",parent,rom);
 f=fopen(archive,"rb");if(!f||fseek(f,0,SEEK_END))goto done;long total=ftell(f);if(total<22||total>MAX_ZIP)goto done;
 size_t ts=total>65557?65557:(size_t)total;tail=malloc(ts);if(!tail||read_at(f,total-ts,tail,ts))goto done;
 long e=-1;for(long i=(long)ts-22;i>=0;i--)if(u32(tail+i)==0x06054b50&&i+22+u16(tail+i+20)==(long)ts){e=i;break;}if(e<0)goto done;
 unsigned char*h=tail+e;unsigned entries=u16(h+10);uint32_t cd=u32(h+16),cd_size=u32(h+12);if(u16(h+4)||u16(h+6)||u16(h+8)!=entries||!entries||entries>2048||(uint64_t)cd+cd_size>(uint64_t)total-ts+e)goto done;
 char prefix[96];snprintf(prefix,sizeof prefix,"%s/",!strcmp(rom,"stock")?"Apps/Nxt_Retro_Desk":!strcmp(rom,"nextui")?"Tools/tg5040/NXT Retro Desk.pak":"Tools/NXT Retro Desk.pak");size_t prefix_n=strlen(prefix);uint64_t expanded=0;uint32_t pos=cd;int extracted=0;
 for(unsigned i=0;i<entries;i++){
  unsigned char c[46];if((uint64_t)pos+46>cd+cd_size||read_at(f,pos,c,sizeof c)||u32(c)!=0x02014b50)goto done;
  unsigned flags=u16(c+8),method=u16(c+10),nl=u16(c+28),el=u16(c+30),cl=u16(c+32);uint32_t size=u32(c+24),packed=u32(c+20),offset=u32(c+42),attr=u32(c+38);unsigned type=(attr>>16)&0170000;
  if(!nl||nl>700||(flags&~(8u|2048u))||(method!=0&&method!=8)||size>(40u<<20)||(expanded+=size)>MAX_TOTAL||u16(c+34)||(type&&type!=0100000&&type!=0040000)||(uint64_t)offset+30+packed>cd)goto done;
  char name[704];if(fread(name,1,nl,f)!=nl)goto done;name[nl]=0;if(strlen(name)!=nl||!safe(name))goto done;
  pos+=46+nl+el+cl;if(pos>cd+cd_size)goto done;
  if(strncmp(name,prefix,prefix_n))continue;const char*rel=name+prefix_n;if(!*rel||name[nl-1]=='/')continue;
  if(!strncmp(rel,"userdata/",9)||!strncmp(rel,"data/",5)||!strncmp(rel,".ota",4))goto done;
  if(snprintf(p,sizeof p,"%s/%s",stage,rel)>=(int)sizeof p)goto done;
  int mode=(!strcmp(rel,"launch.sh")||strstr(rel,".sh")||!strcmp(rel,"bin/tg5040/nxt-retro-desk")||!strcmp(rel,"bin/tg5040/nxt-desk-ancs"))?0755:0644;
  if(extract(f,offset,flags,method,packed,size,u32(c+16),name,p,mode))goto done;extracted++;
 }
 if(!extracted)goto done;
 snprintf(p,sizeof p,"%s/bin/tg5040/nxt-retro-desk",stage);unsigned char elf[20];FILE*bin=fopen(p,"rb");if(!bin)goto done;int valid=fread(elf,1,20,bin)==20&&!memcmp(elf,"\177ELF",4)&&elf[4]==2&&elf[5]==1&&u16(elf+18)==183;fclose(bin);if(!valid)goto done;
 snprintf(p,sizeof p,"%s/launch.sh",stage);if(access(p,X_OK))goto done;
 snprintf(p,sizeof p,"%s/release.json",stage);FILE*meta=fopen(p,"rb");if(!meta)goto done;char info[512];size_t n=fread(info,1,sizeof info-1,meta);info[n]=0;fclose(meta);char marker[40];snprintf(marker,sizeof marker,"\"rom\": \"%s\"",rom);if(!strstr(info,marker))goto done;
 if(remove_tree(backup))goto done;
 if(rename(live,backup))goto done;
 if(rename(stage,live)){rename(backup,live);goto done;}stage[0]=0;sync();result=0;
 fprintf(stderr,"OTA: installed; prior app retained in %s\n",backup);
done:
 if(f)fclose(f);free(tail);if(stage[0])remove_tree(stage);if(lock>=0)close(lock);if(result)fprintf(stderr,"OTA: installation failed; current app preserved\n");return result;
}
#ifdef OTA_INSTALL_TEST
int main(int argc,char**argv){return argc==5?ota_install(argv[1],argv[2],argv[3],argv[4]):2;}
#endif
