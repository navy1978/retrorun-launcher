// Reproduce vendor exFAT: renameat2 flags and hard links are unsupported.
#include <errno.h>
int renameat2(int a,const char* b,int c,const char* d,unsigned flags){(void)a;(void)b;(void)c;(void)d;(void)flags;errno=EINVAL;return -1;}
int linkat(int a,const char* b,int c,const char* d,int flags){(void)a;(void)b;(void)c;(void)d;(void)flags;errno=EOPNOTSUPP;return -1;}
