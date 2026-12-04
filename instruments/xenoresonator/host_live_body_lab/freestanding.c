#include <stddef.h>
void *memset(void *p,int x,size_t n){unsigned char *q=p;while(n--)*q++=(unsigned char)x;return p;}
