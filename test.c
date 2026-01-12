#include "co.h"

#include <stdio.h>
#include<unistd.h>
void entry(void *arg) {
	int i = 5;  
	while (i --) {
		      printf("%s", (const char *)arg);
		          co_yield();
	    }
}

int main(void**args, int argz) {
	while(1){
	  struct co *co1 = co_start("co1", entry, "a");
	    struct co *co2 = co_start("co2", entry, "b");
	     co_wait(co1); // never returns
	     co_wait(co2);
	}
}
