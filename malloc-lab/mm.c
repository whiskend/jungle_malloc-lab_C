/*
 * mm-naive.c - The fastest, least memory-efficient malloc package.
 *
 * 👉 가장 단순한 malloc 구현
 * 👉 힙을 계속 늘리기만 하고, free/reuse/coalesce 없음
 */

#include <stdio.h>      // 표준 입출력
#include <stdlib.h>     // 일반 유틸
#include <assert.h>     // 디버깅용 assert
#include <unistd.h>     // sbrk 관련
#include <string.h>     // memcpy

#include "mm.h"         // malloc 인터페이스
#include "memlib.h"     // mem_sbrk 제공

#include "config.h"

/*********************************************************
 * 팀 정보 (채점용)
 ********************************************************/
team_t team = {
    "ateam",                 // 팀 이름
    "Harry Bovik",           // 첫 번째 멤버 이름
    "bovik@cs.cmu.edu",      // 이메일
    "",                      // 두 번째 멤버 이름
    ""};                     // 두 번째 이메일

/* 8바이트 정렬 */
#define WSIZE 4
#define DSIZE 8
#define CHUNKSIZE (1<<12) // 4096(2^12)(4kb) 힙을 한 번에 얼마나 늘릴지 정해놓은 상수

#define MAX(x,y) ((x) > (y)? (x) : (y))

#define PACK(size, alloc) ((size) | alloc) // size + alloc 비트를 하나의 값으로 합치는 역할

#define GET(p) (*(unsigned int *)(p)) // 헤더값 읽기
#define PUT(p, val) (*(unsigned int *)(p) = (val)) // 헤더값 변경

#define GET_SIZE(p) (GET(p) & ~0x7) // 0x7: 1111 1000
#define GET_ALLOC(p) (GET(P) & 0x1)

#define HDRP(bp) ((char *)(bp) - WSIZE)
#define FTRP(bp) ((char*)(bp) - GET_SIZE(HDRP(bp)) - DSIZE)

#define NEXT_BLKP(bp) ((char*)(bp) + GET_SIZE((char *)(bp) - WSIZE))
#define PREV_BLKP(bp) ((char*)(bp) - GET_SIZE((char *)(bp) - DSIZE))

/* size를 8의 배수로 올림 */
#define ALIGN(size) (((size) + (ALIGNMENT - 1)) & ~0x7)

/* size_t 크기를 8바이트 정렬 */
#define SIZE_T_SIZE (ALIGN(sizeof(size_t)))

static char* heap_listp;

/*
 * mm_init - 초기화
 */
int mm_init(void)
{
    // 첫 번째 빈 힙 만들기
    if ((heap_listp = mem_sbrk(4*WSIZE)) == (void *)-1)
        return -1;
    
    PUT(heap_listp, 0);
    PUT(heap_listp + (1*WSIZE), PACK(DSIZE, 1));
    PUT(heap_listp + (2*WSIZE), PACK(DSIZE, 1));
    PUT(heap_listp + (3*WSIZE), PACK(0,1));
    heap_listp += (2*WSIZE);

    if (extend_heap(CHUNKSIZE/WSIZE) == NULL)
        return -1;

    return 0;   // 초기화할 구조 없음
}

static void *extend_heap(size_t words)
{
    char *bp;
    size_t size;

    size = (words%2) ? (words+1)*WSIZE : words*WSIZE; // 4를 곱해서, 8바이트 정렬 맞추기
    if ((long)(bp = mem_sbrk(size)) == -1)
        return NULL;

    PUT(HDRP(bp), PACK(size, 0));
    PUT(FTRP(bp), PACK(size, 0));
    PUT(HDRP(NEXT_BLKP(bp)), PACK(0,1));

    return coalesce(bp);

}

/*
 * mm_malloc - 메모리 할당
 */
void *mm_malloc(size_t size)
{
    // payload + size 저장 공간을 더한 뒤 8바이트 정렬
    int newsize = ALIGN(size + SIZE_T_SIZE);

    // 힙을 늘림 (brk 증가)
    void *p = mem_sbrk(newsize);

    // 실패 시 NULL 반환
    if (p == (void *)-1)
        return NULL;
    else
    {
        // 블록 시작 위치에 요청 size 저장 (간이 header 역할)
        *(size_t *)p = size;

        // 사용자에게는 header 뒤(payload 시작 주소)를 반환
        return (void *)((char *)p + SIZE_T_SIZE);
    }
}

/*
 * mm_free - 아무 것도 안 함
 */
void mm_free(void *ptr)
{
    // naive 구현에서는 free 무시 (재사용 없음)
}

/*
 * mm_realloc - 단순 구현
 */
void *mm_realloc(void *ptr, size_t size)
{
    void *oldptr = ptr;    // 기존 포인터
    void *newptr;          // 새로 할당할 포인터
    size_t copySize;       // 복사할 크기

    // 새 메모리 할당
    newptr = mm_malloc(size);

    if (newptr == NULL)
        return NULL;

    // 기존 블록의 size를 header에서 가져옴
    copySize = *(size_t *)((char *)oldptr - SIZE_T_SIZE);

    // 새 size보다 크면 잘라서 복사
    if (size < copySize)
        copySize = size;

    // 데이터 복사
    memcpy(newptr, oldptr, copySize);

    // 기존 메모리 해제 (실제로는 아무 일도 안 일어남)
    mm_free(oldptr);

    return newptr;
}
