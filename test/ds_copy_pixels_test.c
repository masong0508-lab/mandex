/* Compare every byte including the guard space around aligned and
   misaligned rows. Include the actual top-screen cache transfer size. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../ds/source/ds_copy_pixels.h"
enum { N = 256*192 };
static uint8_t src[N+32] __attribute__((aligned(4)));
static uint8_t dst[N+32] __attribute__((aligned(4))), ref[N+32];
int main(void){
  static const size_t lengths[]={0,1,15,16,17,31,32,63,64,65,127,128,192,255,256,257,512,7200,N-1,N};
  int count=0;
  for(size_t i=0;i<sizeof src;i++)src[i]=(uint8_t)(i*23+(i>>8)*7);
  for(int x=0;x<4;x++)for(int y=0;y<4;y++)
    for(unsigned i=0;i<sizeof lengths/sizeof lengths[0];i++){
      memset(dst,0xcd,sizeof dst);
      memset(ref,0xcd,sizeof ref);
      memcpy(ref+y+8,src+x+8,lengths[i]);
      ds_copy_pixels(dst+y+8,src+x+8,lengths[i]);
      assert(memcmp(ref,dst,sizeof dst)==0);
      assert(!ds_changed(dst+y+8,src+x+8,lengths[i]));
      /* Cover mismatches inside each word, on block boundaries and
         in the short tail after the last complete 16-byte group. */
      for(size_t j=0;j<lengths[i];j++){
        if(j>=33 && j+17<lengths[i])continue;
        dst[y+8+j]^=0x80;
        assert(ds_changed(dst+y+8,src+x+8,lengths[i]));
        dst[y+8+j]^=0x80;
      }
      count++;
    }
  printf("DS_COPY_PASS cases=%d including 256-byte rows and 48 KiB screens\n",count);
}
