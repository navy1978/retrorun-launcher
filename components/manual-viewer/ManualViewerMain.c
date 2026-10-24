/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Small standalone MuPDF adapter; never linked into the SDL launcher.
 * One bounded page -> uncompressed BMP, avoiding PNG compression on RK3326.
 */
#include <mupdf/fitz.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

static unsigned number(fz_context *ctx,const char *text,unsigned maximum)
{
 char *end=NULL;errno=0;unsigned long value=strtoul(text,&end,10);
 if(errno || !*text || *end || !value || value>maximum)fz_throw(ctx,FZ_ERROR_ARGUMENT,"Unsupported manual size or page");
 return (unsigned)value;
}
static void little(unsigned char *p,uint32_t value)
{
 p[0]=value;p[1]=value>>8;p[2]=value>>16;p[3]=value>>24;
}
static void bitmap(fz_context *ctx,fz_pixmap *pix,const char *path)
{
 int w=fz_pixmap_width(ctx,pix),h=fz_pixmap_height(ctx,pix),stride=fz_pixmap_stride(ctx,pix);
 const int channels=fz_pixmap_components(ctx,pix);
 if(w<1 || h<1 || (uint64_t)w*h>4*1024*1024 || channels!=3)fz_throw(ctx,FZ_ERROR_LIMIT,"Unsupported manual bitmap");
 const size_t row=((size_t)w*3+3)&~(size_t)3;
 unsigned char header[54]={0},*buffer=malloc(row);
 if(!buffer)fz_throw(ctx,FZ_ERROR_SYSTEM,"Manual buffer unavailable");
 int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
 if(fd<0){free(buffer);fz_throw(ctx,FZ_ERROR_SYSTEM,"Cannot create manual page");}
 FILE *out=fdopen(fd,"wb");
 if(!out){close(fd);unlink(path);free(buffer);fz_throw(ctx,FZ_ERROR_SYSTEM,"Cannot store manual page");}
 header[0]='B';header[1]='M';little(header+2,54+(uint32_t)(row*h));little(header+10,54);little(header+14,40);
 little(header+18,(uint32_t)w);little(header+22,(uint32_t)-h);header[26]=1;header[28]=24;little(header+34,(uint32_t)(row*h));
 int good=fwrite(header,1,sizeof(header),out)==sizeof(header);
 const unsigned char *samples=fz_pixmap_samples(ctx,pix);
 for(int y=0;good && y<h;++y){
  const unsigned char *source=samples+(size_t)y*stride;memset(buffer,0,row);
  for(int x=0;x<w;++x){buffer[x*3]=source[x*3+2];buffer[x*3+1]=source[x*3+1];buffer[x*3+2]=source[x*3];}
  good=fwrite(buffer,1,row,out)==row;
 }
 if(fclose(out))good=0;free(buffer);
 if(!good){unlink(path);fz_throw(ctx,FZ_ERROR_SYSTEM,"Cannot write manual page");}
}
int main(int argc,char **argv)
{
 const int info=argc==3 && !strcmp(argv[1],"--info");
 const int render=argc==6 && !strcmp(argv[1],"--render");
 if(!info && !render){fprintf(stderr,"Usage: retrorun-manual-viewer --info PDF | --render PDF PAGE MAX_EDGE OUTPUT.bmp\n");return 2;}
 fz_context *ctx=fz_new_context(NULL,NULL,32*1024*1024);if(!ctx)return 1;
 fz_document *doc=NULL;fz_page *page=NULL;fz_pixmap *pix=NULL;int result=0;
 fz_var(doc);fz_var(page);fz_var(pix);fz_var(result);
 fz_try(ctx){
  fz_register_document_handlers(ctx);doc=fz_open_document(ctx,argv[2]);
  if(fz_needs_password(ctx,doc))fz_throw(ctx,FZ_ERROR_ARGUMENT,"Encrypted manual unavailable");
  const int count=fz_count_pages(ctx,doc);if(count<1 || count>2000)fz_throw(ctx,FZ_ERROR_LIMIT,"Unsupported manual page count");
  if(info)printf("%d\n",count);
  else{
   unsigned selected=number(ctx,argv[3],(unsigned)count),edge=number(ctx,argv[4],2048);
   page=fz_load_page(ctx,doc,(int)selected-1);fz_rect bounds=fz_bound_page(ctx,page);
   const float width=bounds.x1-bounds.x0,height=bounds.y1-bounds.y0;
   if(!isfinite(width) || !isfinite(height) || width<=0 || height<=0)fz_throw(ctx,FZ_ERROR_FORMAT,"Invalid manual page bounds");
   const float scale=(edge-.01f)/fmaxf(width,height);fz_matrix matrix=fz_scale(scale,scale);
   matrix.e=-bounds.x0*scale;matrix.f=-bounds.y0*scale;
   pix=fz_new_pixmap_from_page(ctx,page,matrix,fz_device_rgb(ctx),0);bitmap(ctx,pix,argv[5]);
  }
 }
 fz_always(ctx){fz_drop_pixmap(ctx,pix);fz_drop_page(ctx,page);fz_drop_document(ctx,doc);}
 fz_catch(ctx){fprintf(stderr,"Manual cannot be rendered\n");result=1;}
 fz_drop_context(ctx);return result;
}
