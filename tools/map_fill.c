/* greedy exemplar fill: for every masked pixel the offset of the ground pixel that replaces it */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 1536
#define H 1280
static unsigned char m[W*H],bad[W*H],known[W*H],pal[768];static int sx[W*H],sy[W*H];static float c[W*H][3];
#define R 3
int main(int n,char**a){FILE*f=fopen(a[1],"rb");fread(m,1,W*H,f);fclose(f);f=fopen(a[2],"rb");fread(pal,1,768,f);fclose(f);
f=fopen(a[3],"rb");fread(bad,1,W*H,f);fclose(f);     /* 1 to fill, 2 never a source */
for(int i=0;i<W*H;i++){known[i]=bad[i]!=1;for(int k=0;k<3;k++)c[i][k]=pal[m[i]*3+k];}
for(;;){int best=-1,bn=-1;for(int i=0;i<W*H;i++)if(!known[i]){int x=i%W,y=i/W,k=0;for(int v=-R;v<=R;v++)for(int u=-R;u<=R;u++)if(x+u>=0&&x+u<W&&y+v>=0&&y+v<H)k+=known[(y+v)*W+x+u];if(k>bn){bn=k;best=i;}}
if(best<0)break;int x=best%W,y=best/W;float bd=1e30;int bx=0,by=0;
for(int q=y-40;q<=y+40;q++)for(int p=x-60;p<=x+60;p++){if(p<R||q<R||p>=W-R||q>=H-R||bad[q*W+p]||abs(p-x)>126||abs(q-y)>126)continue;
float d=0;for(int v=-R;v<=R&&d<bd;v++)for(int u=-R;u<=R;u++){int X=x+u,Y=y+v;if(X<0||Y<0||X>=W||Y>=H||!known[Y*W+X])continue;if(bad[(q+v)*W+p+u]){d+=4000;continue;}
for(int k=0;k<3;k++){float e=c[Y*W+X][k]-c[(q+v)*W+p+u][k];d+=e*e;}}
d+=2*(abs(p-x)+abs(q-y));if(d<bd){bd=d;bx=p;by=q;}}
m[best]=m[by*W+bx];memcpy(c[best],c[by*W+bx],12);known[best]=1;sx[best]=bx-x;sy[best]=by-y;}
f=fopen(a[4],"wb");for(int i=0;i<W*H;i++)if(bad[i]==1){int v[3]={i,sx[i],sy[i]};fwrite(v,4,3,f);}fclose(f);f=fopen(a[5],"wb");fwrite(m,1,W*H,f);fclose(f);}
