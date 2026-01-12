#include"co.h"
#include<assert.h>
#include<setjmp.h>
#include<stdlib.h>
#include<stdint.h>
#define uint8_t u_int8_t
#define memory_size 1 << 16
static inline void stack_switch_call(void* sp, void* entry, uintptr_t arg) {
	asm volatile (
#if __x86_64__
		"movq %0, %%rsp; movq %2, %%rdi; jmp *%1"
		: : "b"((uintptr_t)sp), "d"(entry), "a"(arg) : "memory"
#else
		"movl %0, %%esp; movl %2, 4(%0); jmp *%1"
		: : "b"((uintptr_t)sp - 8), "d"(entry), "a"(arg) : "memory"
#endif
		);
}
static jmp_buf main_buf;
void change_co();

enum co_state {
	NEW = 1, RUNNING, WAIT, DEAD,
};
struct co {
	void (*entry)(void*);
	void* args;
	jmp_buf jbuf;
	const char* name;
	uint8_t stack[memory_size];
	enum co_state STATE;
	struct co* waiter;
};
static uint8_t co_num = 0;
static struct co* cur_co = NULL, *wait_co = NULL;
static jmp_buf start_buf;
void exit_func() {
	if(cur_co -> STATE == NEW){
		cur_co -> STATE = DEAD;
		--co_num;
		longjmp(start_buf, 1);
	}
	cur_co->STATE = DEAD;
	--co_num;
	if (cur_co == wait_co)longjmp(main_buf, 1);
	change_co();
	longjmp(cur_co->jbuf, 1);
}
struct co* co_start(const char* name, void (*func)(void*), void* args) {
	static struct co* cor = NULL;
	cor = (struct co*)malloc(sizeof(struct co));
	cor->name = name;
	cor->entry = func;
	cor->args = args;
	cor->STATE = NEW;
	cor->waiter = cur_co;
	cur_co = cor;
	++co_num;
	uint8_t ret = setjmp(start_buf);
	if (ret == 0) {
		void* ptr = cor->stack + (memory_size)-8;
		*(unsigned long*)(ptr) = (unsigned long)(exit_func);
		stack_switch_call(ptr, cor->entry, (uintptr_t)cor->args);
	}
	return cor;
}
//change state
void change_co() {
	assert(cur_co != NULL);
	assert(co_num != 0);
	uint8_t step = rand() % co_num;
	if (cur_co->STATE == DEAD) {
		++step;
	}
	struct co* tmp = cur_co;
	while (tmp->waiter)tmp = tmp->waiter;//last node
	while (step--) {
		tmp->waiter = cur_co;
		cur_co = cur_co->waiter;
		tmp = tmp->waiter;
		tmp->waiter = NULL;
		if (cur_co->STATE == DEAD) {
			step++;
		}
	}
}
void co_yield() {
	uint8_t ret = setjmp(cur_co->jbuf);
	if (ret == 0) {
		if (cur_co->STATE == NEW) {
			cur_co->STATE = WAIT;
			longjmp(start_buf, 1);
		}
		else if (cur_co->STATE == RUNNING) {
			cur_co->STATE = WAIT;
			change_co();
			longjmp(cur_co->jbuf, 1);
		}
	}
	else if (ret == 1) {
		cur_co -> STATE = RUNNING;
		return;
	}
}
void erase(struct co* cor) {
	if (cur_co == cor) { cur_co = cur_co->waiter, free(cor); return; }
	struct co* tmp = cur_co;
	while (tmp->waiter != cor) {
		tmp = tmp->waiter;
	}
	tmp->waiter = tmp->waiter->waiter;
	free(cor);
	cor = NULL;
}
//run the coroutine, until state = dead  
void co_wait(struct co* cor) {
	wait_co = cor;
	int ret = setjmp(main_buf);
	if (wait_co->STATE == DEAD) {
		erase(wait_co);
		return;
	}
	if (ret == 0) {
		if (cor != cur_co) {
			struct co* tmp = cur_co;
			while (tmp->waiter) {
				if (tmp->waiter == cor)break;
				tmp = tmp->waiter;
			}
			tmp->waiter = cur_co;
			struct co* t1 = cur_co->waiter;
			cur_co->waiter = cor->waiter;
			cor->waiter = t1;
			cur_co = cor;
		}
		longjmp(cur_co->jbuf, 1);
	}
}

