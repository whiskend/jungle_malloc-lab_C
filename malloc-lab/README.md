# CS:APP Malloc Lab

학생용 배포 파일입니다.

> Copyright (c) 2002, R. Bryant and D. O'Hallaron, All rights reserved.  
> 허가 없이 사용, 수정 또는 복사할 수 없습니다.

## 주요 파일

- `mm.{c,h}`  
  구현해야 할 malloc 패키지 솔루션입니다. `mm.c`는 여러분이 제출하게 될 파일이며, 유일하게 수정해야 하는 파일입니다.
- `mdriver.c`  
  `mm.c` 파일을 테스트하는 malloc 드라이버 프로그램입니다.
- `short{1,2}-bal.rep`  
  시작 단계에서 도움을 줄 두 개의 아주 작은 트레이스(trace) 파일입니다.
- `Makefile`  
  드라이버를 빌드하는 파일입니다.

## 드라이버를 위한 기타 지원 파일들

- `config.h`  
  malloc lab 드라이버를 설정하는 파일입니다.
- `fsecs.{c,h}`  
  다양한 타이머 패키지를 위한 래퍼(wrapper) 함수입니다.
- `clock.{c,h}`  
  Pentium 및 Alpha의 사이클 카운터에 접근하기 위한 루틴입니다.
- `fcyc.{c,h}`  
  사이클 카운터 기반의 타이머 함수입니다.
- `ftimer.{c,h}`  
  인터벌 타이머와 `gettimeofday()` 기반의 타이머 함수입니다.
- `memlib.{c,h}`  
  힙(heap)과 `sbrk` 함수를 모델링하는 파일입니다.

## 드라이버 빌드 및 실행 방법

드라이버를 빌드하려면 셸에 아래 명령어를 입력하세요.

```bash
make
```

작은 테스트 트레이스 파일로 드라이버를 실행하려면 다음과 같이 입력하세요.

```bash
mdriver -V -f short1-bal.rep
```

`-V` 옵션은 도움이 되는 추적 정보와 요약 정보를 출력합니다.

드라이버 플래그 목록을 확인하려면 다음과 같이 입력하세요.

```bash
mdriver -h
```
