#include <stdio.h>      // 표준 입출력
#include <stdlib.h>     // 일반 유틸
#include <assert.h>     // 디버깅용 assert
#include <unistd.h>     // sbrk 관련
#include <string.h>     // memcpy

#include "mm.h"         // malloc 인터페이스
#include "memlib.h"     // mem_sbrk 제공

#include "config.h"     // 정렬 상수(ALIGNMENT) 등 설정값을 가져오는 헤더

/*********************************************************
 * 팀 정보 (채점용)
 ********************************************************/
team_t team = {         // 채점 시스템이 사용할 팀 정보 구조체 초기화
    "ateam",                 // 팀 이름
    "Harry Bovik",           // 첫 번째 멤버 이름
    "bovik@cs.cmu.edu",      // 이메일
    "",                      // 두 번째 멤버 이름
    ""};                     // 두 번째 이메일

/* 8바이트 정렬 */
#define WSIZE 4   // 워드 크기 (헤더/풋터 크기 = 4바이트)
#define DSIZE 8   // 더블 워드 (정렬 기준 = 8바이트)
#define CHUNKSIZE (1<<12) // 4096(2^12)(4kb) 힙을 한 번에 얼마나 늘릴지 정해놓은 상수

#define MAX(x,y) ((x) > (y)? (x) : (y)) // 둘 중 큰 값 반환

#define PACK(size, alloc) ((size) | alloc) // size + alloc 비트를 하나의 값으로 합치는 역할

#define GET(p) (*(unsigned int *)(p)) // p 주소에서 4바이트 값 읽기 (헤더/풋터 읽기)
#define PUT(p, val) (*(unsigned int *)(p) = (val)) // p 주소에 4바이트 값 쓰기 (헤더/풋터 쓰기)

#define GET_SIZE(p) (GET(p) & ~0x7) // 하위 3비트 제거 → 순수 size만 추출
#define GET_ALLOC(p) (GET(p) & 0x1) // 마지막 1비트만 추출 → alloc 여부

#define HDRP(bp) ((char *)(bp) - WSIZE) // payload 포인터(bp) → header 위치로 이동
#define FTRP(bp) ((char*)(bp) + GET_SIZE(HDRP(bp)) - DSIZE) // payload 기준 footer 위치 계산

#define NEXT_BLKP(bp) ((char*)(bp) + GET_SIZE((char *)(bp) - WSIZE)) // 다음 블록의 payload 주소
#define PREV_BLKP(bp) ((char*)(bp) - GET_SIZE((char *)(bp) - DSIZE)) // 이전 블록의 payload 주소

/* size를 8의 배수로 올림 */
#define ALIGN(size) (((size) + (ALIGNMENT - 1)) & ~0x7) // 8바이트 정렬

/* size_t 크기를 8바이트 정렬 */
#define SIZE_T_SIZE (ALIGN(sizeof(size_t))) // size_t 크기를 정렬

static char* heap_listp; // 힙의 시작(기준) 포인터

static void *extend_heap(size_t words); // 힙을 words 개수만큼 확장하는 내부 함수 선언
static void *coalesce(void *bp); // 인접한 가용 블록을 병합하는 내부 함수 선언
static void *find_fit(size_t asize); // 요청 크기에 맞는 가용 블록을 찾는 내부 함수 선언
static void place(void *bp, size_t asize); // 찾은 블록에 실제 할당을 반영하는 내부 함수 선언


void *mm_realloc(void *ptr, size_t size) // realloc 기능을 수행하는 함수 정의 시작
{
    void *oldptr = ptr; // 기존 블록 주소를 oldptr에 저장
    void *newptr; // 새로 할당받을 블록 주소를 저장할 변수
    size_t copySize; // 기존 데이터 중 몇 바이트를 복사할지 저장할 변수

    newptr = mm_malloc(size); // 요청한 새 크기만큼 새로운 블록을 할당
    if (newptr == NULL) // 새 블록 할당이 실패했는지 검사
        return NULL; // 실패했으면 NULL 반환
    copySize = *(size_t *)((char *)oldptr - SIZE_T_SIZE); // 기존 블록 앞쪽 메타데이터에서 복사할 크기 읽기
    if (size < copySize) // 새 요청 크기가 기존 복사 크기보다 작은지 검사
        copySize = size; // 더 작은 쪽만 복사하도록 크기 조정
    memcpy(newptr, oldptr, copySize); // 기존 데이터 내용을 새 블록으로 복사
    mm_free(oldptr); // 기존 블록을 해제
    return newptr; // 새 블록의 payload 주소 반환
}

/*
 * mm_init - heap_listp를 힙 전체 시작 주소로
 */
int mm_init(void) // 힙 초기 구조를 세팅하는 초기화 함수 정의 시작
{
    if ((heap_listp = mem_sbrk(4*WSIZE)) == (void *)-1) // 힙에서 16바이트 확보 (초기 구조 생성)
        return -1; // 초기 힙 확보 실패 시 초기화 실패 반환
    
    PUT(heap_listp, 0); // padding: 정렬 맞추기용 더미 값
    PUT(heap_listp + (1*WSIZE), PACK(DSIZE, 1)); // prologue header (크기 8, 할당 상태)
    PUT(heap_listp + (2*WSIZE), PACK(DSIZE, 1)); // prologue footer (header와 동일)
    PUT(heap_listp + (3*WSIZE), PACK(0,1)); // epilogue header (크기 0, 힙 끝 표시)
    heap_listp += (2*WSIZE); // payload 위치를 가리키도록 이동

    if (extend_heap(CHUNKSIZE/WSIZE) == NULL) // 초기 free block 생성. 실패시 -1 반환하고 프로그램 종료.
        return -1; // 초기 free block 생성 실패 시 초기화 실패 반환

    return 0;   // 초기화 완료
}

/*
 * mm_malloc - 메모리 할당
 */
void *mm_malloc(size_t size) // 테스터로부터 요청 크기를 인자로 받아, malloc 기능을 수행하는 함수 정의 시작
{
    size_t asize;      // 실제로 할당할 블록 크기 (정렬 + 오버헤드 포함하기 때문에 요청한 거보다 더 커진다)
    size_t extendsize; // 힙을 얼마나 늘릴지 결정하는 변수
    char *bp;          // 블록 포인터 (payload 시작 주소) 엄청 중요한 불변조건: 이 코드에서는 bp는 항상 “payload의 시작 주소”를 가리킨다. bp로부터 워드 사이즈를 뺀다던가 해서 헤더의 주소를 가리키긴 하지만 절대 bp가 'payload 시작 주소' 외의 다른 것을 가리킬 일은 없다.

    // 요청 크기가 0이면 아무것도 할당하지 않고 NULL 반환
    if (size == 0)
        return NULL;

    // 블록 크기 계산 (헤더/풋터 + 정렬 포함)
    if (size <= DSIZE) // 요청 크기가 최소 payload 기준보다 작으면
        asize = 2 * DSIZE; // 최소 블록 크기 준다. (헤더+풋터 포함해서 16바이트)
    else
        // 요청한 size에 header/footer를 더하고, 8바이트 배수로 올림해서 실제 블록 크기(asize)를 만든다
        asize = DSIZE * ((size + (DSIZE) + (DSIZE - 1)) / DSIZE);

    // 가용 리스트에서 맞는 블록 찾기
    if ((bp = find_fit(asize)) != NULL) { // 적절한 free block을 찾으면 중괄호 실행
        place(bp, asize); // 찾은 블록에 데이터 배치 (필요하면 분할)
        return bp;        // payload 주소 반환
    }

    // 위에 if문에서 맞는 블록이 못 찾았으면 힙 확장. 그러니까 else가 생략된 거라고 생각하면 됨.
    extendsize = MAX(asize, CHUNKSIZE); // 기본 확장 크기보다 요청 크기가 더 클 수도 있으니까 MAX로 비교

    // 힙 확장 시도 (실패하면 NULL 반환)
    if ((bp = extend_heap(extendsize / WSIZE)) == NULL) // 필요한 만큼 힙 확장을 시도
        return NULL; // 힙 확장 실패 시 NULL 반환

    // 새로 만든 free block에 할당
    place(bp, asize); // 방금 확장해서 얻은 free block에 할당 반영

    // payload 주소 반환
    return bp; // 최종적으로 할당된 블록의 payload 주소 반환
}

static void *find_fit(size_t asize) // first-fit 방식으로 가용 블록을 찾는 내부 함수 정의 시작
{
    void *bp; // 블록을 순회할 포인터 (payload 기준)

    // heap_listp부터 시작해서 힙 끝까지 순회
    for (bp = heap_listp; GET_SIZE(HDRP(bp)) > 0; bp = NEXT_BLKP(bp)) // 에필로그 전까지 한 블록씩 이동하며 순회
    {
        // 현재 블록이 free 상태이고, 크기가 충분한지 확인
        if (!GET_ALLOC(HDRP(bp)) && (asize <= GET_SIZE(HDRP(bp)))) // 현재 블록이 비어 있고 요청 크기를 수용 가능한지 검사
        {
            return bp; // 조건 만족하면 해당 블록 반환
        }
    }

    return NULL; // 끝까지 못 찾으면 NULL 반환
}

// 찾아낸 free block에 실제로 할당을 적용하는 함수
static void place(void *bp, size_t asize) // free block에 allocated 표시를 하고 필요시 분할하는 내부 함수 정의 시작
{
    size_t csize = GET_SIZE(HDRP(bp)); // 현재 free block의 전체 크기

    // 남는 공간이 최소 블록 크기(2*DSIZE) 이상이면 분할
    if ((csize - asize) >= (2 * DSIZE)) // 할당 후 남는 공간이 새 free block이 될 만큼 충분한지 검사
    {
        // 현재 블록을 할당 상태로 변경
        PUT(HDRP(bp), PACK(asize, 1)); // header에 size + alloc=1 저장
        PUT(FTRP(bp), PACK(asize, 1)); // footer도 동일하게

        // 남은 부분을 새로운 free block으로 생성
        bp = NEXT_BLKP(bp); // 다음 블록 위치로 이동

        PUT(HDRP(bp), PACK(csize - asize, 0)); // 남은 크기로 free block header
        PUT(FTRP(bp), PACK(csize - asize, 0)); // free block footer
    }
    else
    {
        // 분할할 만큼 공간이 없으면 전체 블록을 그대로 할당
        PUT(HDRP(bp), PACK(csize, 1)); // 전체 크기를 alloc=1로 변경
        PUT(FTRP(bp), PACK(csize, 1)); // 전체 블록 풋터도 alloc=1로 변경
    }
}

static void *extend_heap(size_t words) // 힙을 확장하고 새 free block을 만드는 내부 함수 정의 시작
{
    char *bp; // 새 블록의 payload 포인터
    size_t size; // 확장할 크기

    size = (words%2) ? (words+1)*WSIZE : words*WSIZE; // 8바이트 정렬 맞추기 (짝수 워드로)
    if ((long)(bp = mem_sbrk(size)) == -1) // 힙 확장
        return NULL; // mem_sbrk 실패 시 NULL 반환

    PUT(HDRP(bp), PACK(size, 0)); // 새 free block header 생성
    PUT(FTRP(bp), PACK(size, 0)); // 새 free block footer 생성
    PUT(HDRP(NEXT_BLKP(bp)), PACK(0,1)); // 새로운 epilogue header 생성

    return coalesce(bp); // 인접 free block과 병합
}

/*
 * mm_free
 */
void mm_free(void *bp) // 블록을 해제하는 함수 정의 시작
{
    size_t size = GET_SIZE(HDRP(bp)); // 현재 블록 크기 가져오기

    PUT(HDRP(bp), PACK(size, 0)); // header를 free 상태로 변경
    PUT(FTRP(bp), PACK(size, 0)); // footer도 동일하게 변경
    coalesce(bp); // 인접 블록과 병합 시도
}

static void *coalesce(void *bp) // 현재 free block을 주변 free block과 합치는 내부 함수 정의 시작
{
    size_t prev_alloc = GET_ALLOC(FTRP(PREV_BLKP(bp))); // 이전 블록 할당 여부
    size_t next_alloc = GET_ALLOC(HDRP(NEXT_BLKP(bp))); // 다음 블록 할당 여부
    size_t size = GET_SIZE(HDRP(bp)); // 현재 블록 크기

    /* Case 1: 앞, 뒤 둘 다 할당됨 */
    if (prev_alloc && next_alloc) { // 양옆 블록 모두 allocated 상태인지 검사
        return bp; // 아무 것도 안 함
    }

    /* Case 2: 앞은 할당, 뒤는 가용 */
    else if (prev_alloc && !next_alloc) { // 다음 블록만 free 상태인지 검사
        size += GET_SIZE(HDRP(NEXT_BLKP(bp))); // 다음 블록과 합침
        PUT(HDRP(bp), PACK(size, 0)); // 현재 블록 헤더를 합쳐진 크기의 free 블록으로 갱신
        PUT(FTRP(bp), PACK(size, 0)); // 현재 블록 풋터를 합쳐진 크기의 free 블록으로 갱신
    }

    /* Case 3: 앞은 가용, 뒤는 할당 */
    else if (!prev_alloc && next_alloc) { // 이전 블록만 free 상태인지 검사
        size += GET_SIZE(HDRP(PREV_BLKP(bp))); // 이전 블록과 합침
        PUT(FTRP(bp), PACK(size, 0)); // 합쳐진 전체 블록의 끝 풋터를 갱신
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0)); // 이전 블록 헤더를 합쳐진 크기로 갱신
        bp = PREV_BLKP(bp); // bp를 이전 블록으로 이동
    }

    /* Case 4: 앞, 뒤 둘 다 가용 */
    else { // 이전과 다음 블록이 모두 free 상태인 경우
        size += GET_SIZE(HDRP(PREV_BLKP(bp))) + // 이전 블록 크기를 현재 size에 더함
                GET_SIZE(HDRP(NEXT_BLKP(bp))); // 양쪽 모두 합침
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0)); // 이전 블록 헤더를 합쳐진 전체 크기로 갱신
        PUT(FTRP(NEXT_BLKP(bp)), PACK(size, 0)); // 다음 블록 풋터를 합쳐진 전체 크기로 갱신
        bp = PREV_BLKP(bp); // 병합 후 시작 블록을 이전 블록으로 맞춤
    }

    return bp; // 병합된 블록 반환
}
