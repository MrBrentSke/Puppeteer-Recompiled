#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static struct {uint64_t fp; unsigned n;} J[]={
{0xF523F26F69764538,64912},{0xCB9BD0241BB0DE67,53280},{0xFDFFAAC1BCD5352E,34704},{0xABD49FC58F53F368,9488},{0x1B6BDAC375C5438D,13840},{0x80435D36E623FAA0,19488},{0x82D0BE145EC28AEE,17424},{0x49C1D6C47E80AF43,24720},{0x5DA195169669A5FF,72464},{0x9804ABA84566F431,20624},{0x48AF2BC79A72CB50,25232},{0xFE031AF67ED048DE,46928},{0x4EC5C59B2D4E508B,6480},{0x2E4EA203CB00F691,4160},{0xB03CEC4C0DA40A4B,48784},{0xA229DC7230E943E6,14288},{0xC6D838B74E38BA21,8784},{0x544F8B7C3859B638,24896}};
int main(int c,char**v){FILE*f=fopen("EBOOT.elf","rb");fseek(f,0,2);long n=ftell(f);rewind(f);uint8_t*b=malloc(n);fread(b,1,n,f);
 int m=sizeof J/sizeof*J; long nb=0;
 for(long o=0;o+0x40<n;o+=128){ int z=1; for(int k=0;k<16;k++) if(b[o+k]) z=0; if(z)continue; nb++;
  int hit=0; for(int i=0;i<m;i++){ if(o+J[i].n>n)continue; uint64_t h=1469598103934665603ULL; unsigned nn=J[i].n; for(unsigned k=0;k<nn;k++){h^=b[o+k];h*=1099511628211ULL;} if(h==J[i].fp){hit=1; J[i].n=1u<<30; char p[99];sprintf(p,"jobs/los/job_%016llX.bin",(unsigned long long)h);FILE*g=fopen(p,"wb");fwrite(b+o,1,nn,g);fclose(g);
   printf("%016llX @EA %lX size %u\n",(unsigned long long)h,o+0x10000,nn);} }
}
 printf("%ld bin2-koppen\n",nb);}
