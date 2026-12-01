# [BBM GDD] 04. 실행 페이즈 · 연출 윈도우 · 턴 라이프사이클 (Turn Lifecycle)

> **상위 기획 규칙**: [game-design-guide.md](file:///e:/Unreal/P_AI_Inven/DIS/.agents/rules/game-design-guide.md)  
> **주요 역할**: 비트 내 6대 실행 페이즈, 4분할 애니메이션 윈도우(2초/비트), 무제한 전략 준비 → 시뮬레이션 → 리롤(1턴 휴식) 상태 머신 단일 진실 공급원

---

## 1. 6대 논리 실행 범주 (6-Phase Logical Pipeline)
동일 비트 내에서 효과 간의 실행 순서는 아래 6단계를 엄격히 준수함:

$$\text{[1. 선 Movement]} \rightarrow \text{[2. 선 버프/디버프]} \rightarrow \text{[3. 방어]} \rightarrow \text{[4. 데미지]} \rightarrow \text{[5. 후 버프/디버프]} \rightarrow \text{[6. 후 Movement]}$$

1. **선 Movement (`PreMovement`)**: 타격 전 자리 이동 (아군 교체, 적 끌어오기 등 진형 확정)
2. **선 버프/디버프 (`PreBuffDebuff`)**: 타격 전 공격력 증가, 취약/약화 징표 부여
3. **방어 (`Defense`)**: `Parry`, `ActiveGuard`, `GainArmor` 발동
4. **데미지 (`Damage`)**: 패링(0 피해) → 가드/방어도 차감 → 잔여 체력 피해 결착
5. **후 버프/디버프 (`PostBuffDebuff`)**: 타격 후 `ApplyStatus`(독/화상) 스택 부여, 흡혈
6. **후 Movement (`PostMovement`)**: 타격 후 넉백(적 밀쳐내기), 반동 후퇴

---

## 2. 4분할 애니메이션 연출 윈도우 (4-Slot Visual Timeline)
1비트(**비트당 2.0초 = 2,000ms**, 1턴 4비트 총 8초 연출)를 6개로 쪼개지 않고 **4개의 연출 윈도우(각 `500ms`)**로 묶어 애니메이션 블렌딩과 결과 시인성을 확보함.

```text
+-----------------------------------------------------------------------------------+
|  Window 1 (0~500ms)     : [1. 선 Movement] 진형 이동 / 대시 모션                    |
|  Window 2 (500~1000ms)  : [2. 선 버프/디버프 + 3. 방어] 차징 / 가드·패링 모션        |
|  Window 3 (1000~1500ms) : [4. 데미지 + 5. 후 버프/디버프] 타격 임팩트 / 독·화상 발동  |
|  Window 4 (1500~2000ms) : [6. 후 Movement] 넉백 / 후퇴 리액션                       |
+-----------------------------------------------------------------------------------+
```

---

## 3. 전투 라이프사이클 프레임워크 (Battle Lifecycle)

```mermaid
stateDiagram-v2
    [*] --> Preparation : 전투 진입 (초기 무기 위치 스냅샷)

    state Preparation {
        [*] --> CheckUsable : 가용 아이템 확인
        CheckUsable --> StrategicEdit : 아이템 존재 -> 시간 제한 없이 배낭 편집
        CheckUsable --> ForceRestPrompt : 가용 아이템 0개 -> 리롤(1턴 휴식) 필요
        StrategicEdit --> BuildNormalQueues : 턴 시작 확정 (4비트 큐 빌드)
        StrategicEdit --> BuildRestQueues : 의도적 리롤 선택 (빈 4비트 큐)
        ForceRestPrompt --> BuildRestQueues : 리롤(1턴 휴식) 실행
    }

    Preparation --> Simulation : 큐 빌드 완료

    state Simulation {
        [*] --> BeatLoop : 1비트 시작 (3D 8타일 우→좌 2칸 누적 점등)
        state BeatLoop {
            [*] --> ExecPreMove : 1. 선 Movement
            ExecPreMove --> ExecPreBuff : 2. 선 버프/디버프
            ExecPreBuff --> ExecDefense : 3. 방어
            ExecDefense --> ExecDamage : 4. 데미지 -> 사망/유령행위 취소
            ExecDamage --> ExecPostBuff : 5. 후 버프/디버프
            ExecPostBuff --> ExecPostMove : 6. 후 Movement -> 승패 체크/플러시
        }
        BeatLoop --> BeatLoop : 다음 비트 (2~4비트, 각 2초·누적 점등 유지)
        BeatLoop --> EndOfBeats : 4비트 완료 (총 8초, 8칸 전체 점등)
    }

    Simulation --> TurnResolution : 4비트 종료 (점등 유지)

    state TurnResolution {
        [*] --> StatusTick : 8. 상태이상 틱 (독/화상) & 스택 -1
        StatusTick --> PostCheck : 9~10. 사망 및 승패 체크
        PostCheck --> LifecycleOrReload : 11. 일반 턴(무기/장비 이관·소모품 차감) or 휴식 턴(무기 초기 위치 복귀)
        LifecycleOrReload --> GenerateIntents : 12. 적군 다음 턴 4비트 인텐트 생성 & 프리뷰 갱신
    }

    TurnResolution --> Preparation : 승패 미결정 시 다음 턴 (8칸 일괄 소등)
    TurnResolution --> BattleEnd : 승리/패배 확정 (8칸 일괄 소등 · 보관 무기·장비 복원)
    BattleEnd --> [*]
```

### 3.1 핵심 라이프사이클 규칙
1. **전략 턴 준비 (시간 제한 폐지)**: 플레이어는 적의 4비트 예고를 보고 시간 압박 없이 배낭을 편집하며 실시간 프리뷰를 확인한 뒤 `턴 시작`을 눌러 확정함.
2. **책임 분리 및 큐 정렬**: 캐릭터는 비트별 효과만 보유하고 전투 시뮬레이터가 비트별(1~4비트)×6대 큐로 분배함. 동일 비트 동일 큐 내에서는 **주인공(좌측) → 적군(우측)** 순서 정렬.
3. **사망자 행위 차단 (`No Ghost Actions`)**: 데미지 단계 직후 사망 판정 시, 사망 액터의 후속 큐 행위는 순회 중 즉시 스킵(`continue`).
4. **동시 사망 = 패배 / 조기 종료 시 전량 플러시**: 동시 사망 시 패배 판정, 승패 확정 시 남아있는 모든 비트 큐를 즉시 플러시하고 시뮬레이션 조기 종료.
5. **아이템 프로파일별 사후 처리 & 리롤(1턴 휴식)**:
   - **무기(`Item.Weapon`)**: 실제 발동된 무기는 `TurnResolution`에 배낭 외 임시 보관함(`UsedWeaponStorage`)으로 이관됨(4비트 Overflow 무기는 배낭 유지).
   - **장비(`OncePerBattle`)**: `UsedEquipmentStorage` 이관(전투 종료 시에만 복원, 리롤 복귀 대상 아님).
   - **소모품(`ConsumeOnUse`)**: 발동 즉시 스택 `-1` 및 `0`이 되면 영구 소멸.
   - **리롤(재장전) 패널티 턴**: 준비 단계 시작 시 사용 가능한 아이템이 없거나 플레이어가 리롤 버튼을 누르면, 플레이어는 **빈 4비트로 1턴을 쉬고 적군만 4비트 행동을 수행**한 뒤(8타일 누적 점등 동일 적용) `UsedWeaponStorage`의 모든 무기가 **전투 시작 시점의 초기 배낭 위치**로 복귀함(슬롯 충돌 시 대기 영역 반환).
6. **3D 8타일 누적 점등 및 초기화**: 시뮬레이션(일반·휴식 턴 공통) 중 우→좌 2칸씩 단일 동일 발광으로 누적 점등되며, `TurnResolution` 종료 후 다음 `Preparation` 진입 시(또는 조기 승패 확정 시) 8칸을 일괄 소등함.
