# Team10

## 개발 환경
- Unreal Engine 5.6.1
- Visual Studio 2022

## 팀원
| 이름 | 역할 |
| --- | --- |
| 차건우 | 아군, 적군 유닛 |
| 김보빈 | 맵, 유닛 디자인 |
| 진혜인 | UI |
| 홍승환 | 게임모드 |
| 신주원 | 증강 |
HEAD


## 브랜치 규칙
- `main`: 발표·제출용 안정 버전
- `develop`: 통합 브랜치
- `feature/작업명/날짜`: 개인 작업 (예: `feature/gamemode/1104`)
- 기본적으로 feature → develop으로 PR. **main으로는 절대 PR 금지**
- 본인 브랜치는 하루 기준으로 새로 만들기
  - 예: 11월 3일에 사용한 브랜치는 3일에만 사용. 4일에는 기존 브랜치를 삭제하고 새로 만들어서 사용
- 작업이 끝나면 **바로바로 PR → 머지** (오래 묵히지 않기)

## 커밋 메시지
| 태그 | 용도 |
| --- | --- |
| `[Feat]` | 기능 추가 및 변경 |
| `[Fix]` | 버그 수정 |
| `[Refactor]` | 동일 기능 유지, 코드 개선 |
| `[Asset]` | 에셋 추가·수정 |
| `[Docs]` | 문서 |
| `[Chore]` | 설정 등 기타 |

예: `[Feat] 웨이브 스폰 시스템 추가`

## 코드 컨벤션
- **네이밍**: PascalCase로 통일 (클래스, 함수, 변수 모두)
- **중괄호**: BSD 스타일 (여는 중괄호를 다음 줄에)
  ```cpp
  void AT10GameMode::StartWave()
  {
      if (bIsReady)
      {
          SpawnEnemies();
      }
  }
  ```
- **접근 지정자**: 기본은 `private`, `public` / `protected`는 필요할 때만
- **함수 배치**: 생명주기 함수(생성자, `BeginPlay`, `Tick`, `EndPlay` 등)를 맨 위에

## 폴더

### C++ 폴더
- 본인이 작업하는 내용은 무조건 별도의 폴더를 만들어 계층 분리 (예: `Source/Team10/Public/Enemy/Monster/...`)
- 다른 사람의 폴더 및 파일은 건들지 않기
- 다른 사람의 폴더 및 파일을 건들 때는 미리 양해를 구한 후 작업
  - 동시에 같은 파일을 건들면 충돌이 무조건 발생하므로, 한 쪽의 작업물이 PR 및 머지가 완료된 후 건들기

```
Source/Team10/
├── Public/
│   ├── GameMode/
│   ├── Tower/
│   ├── Enemy/
│   ├── Augment/
│   ├── UI/
│   └── Data/        # 테이블 행 구조체 (FT10xxxData)
└── Private/
    └── (Public과 동일한 구조)
```
- 네이밍이나 필요한 폴더는 달라질 수 있지만 계층 구조는 똑같이

### 에디터 폴더
```
Content/
└── Team10/
    ├── Maps/          # 레벨 (.umap)
    ├── Blueprints/
    │   ├── GameMode/
    │   ├── Towers/
    │   ├── Enemies/
    │   └── Augments/
    ├── UI/            # 위젯 (WBP_)
    ├── Data/          # 데이터 테이블 (DT_), 데이터 에셋 (DA_)
    ├── Art/
    │   ├── Meshes/
    │   ├── Materials/
    │   ├── Textures/
    │   └── Animations/
    ├── FX/            # 이펙트 (NS_)
    └── Sounds/        # BGM, 효과음
```
- 네이밍이나 필요한 폴더는 달라질 수 있지만 계층 구조는 똑같이

## 파일 네이밍

### C++
- 클래스 앞에 `T10` 붙이기 (예: `AT10GameModeBase`, `FT10WaveData`)
- 파일명은 클래스명에서 접두사(A, U, F)를 뺀 이름 (예: `AT10GameModeBase` → `T10GameModeBase.h / .cpp`)

### 에셋
| 접두사 | 종류 |
| --- | --- |
| `BP_` | 블루프린트 |
| `WBP_` | 위젯 블루프린트 |
| `ABP_` | 애니메이션 블루프린트 |
| `DT_` | 데이터 테이블 |
| `DA_` | 데이터 에셋 |
| `SM_` / `SK_` | 스태틱 / 스켈레탈 메시 |
| `M_` / `MI_` | 머티리얼 / 머티리얼 인스턴스 |
| `T_` | 텍스처 |
| `NS_` | 나이아가라 이펙트 |
| `S_` | 사운드 |
| `L_` | 레벨 |

- 에셋 이름은 영어 PascalCase, 띄어쓰기·한글 금지
origin/develop
