#include "Global/BBMGlobalSettings.h"

UBBMGlobalSettings::UBBMGlobalSettings(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer),
	MaxBeatsPerTurn(4),
	BeatDurationSeconds(2.0f),
	ArenaTilesPerBeatMultiplier(2),
	CenterReservedTileCount(2)
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("BBM Global Settings");

	// 기본 FGenericTeamId 태도 해결 솔버 바인딩
	FGenericTeamId::SetAttitudeSolver(&UBBMGlobalSettings::GetAttitude);
}

FName UBBMGlobalSettings::GetCategoryName() const
{
	return TEXT("Game");
}

FName UBBMGlobalSettings::GetSectionName() const
{
	return TEXT("BBM Global Settings");
}

ETeamAttitude::Type UBBMGlobalSettings::GetAttitude(FGenericTeamId OwnId, FGenericTeamId OtherId)
{
	if (OwnId == OtherId)
	{
		return ETeamAttitude::Friendly;
	}

	const UBBMGlobalSettings* Settings = GetDefault<UBBMGlobalSettings>();
	if (Settings != nullptr)
	{
		const EBBMTeamType OwnTeam = static_cast<EBBMTeamType>(OwnId.GetId());
		const EBBMTeamType OtherTeam = static_cast<EBBMTeamType>(OtherId.GetId());

		const FBBMTeamRelation* OwnRelation = Settings->TeamRelations.Find(OwnTeam);
		if (OwnRelation != nullptr)
		{
			const TEnumAsByte<ETeamAttitude::Type>* Attitude = OwnRelation->Attitudes.Find(OtherTeam);
			if (Attitude != nullptr)
			{
				return *Attitude;
			}
		}
	}

	return ETeamAttitude::Neutral;
}

int32 UBBMGlobalSettings::GetMaxBeatsPerTurn()
{
	const UBBMGlobalSettings* Settings = GetDefault<UBBMGlobalSettings>();
	if (Settings != nullptr)
	{
		return FMath::Max(1, Settings->MaxBeatsPerTurn);
	}
	return 4;
}

float UBBMGlobalSettings::GetBeatDurationSeconds()
{
	const UBBMGlobalSettings* Settings = GetDefault<UBBMGlobalSettings>();
	if (Settings != nullptr)
	{
		return FMath::Max(0.1f, Settings->BeatDurationSeconds);
	}
	return 2.0f;
}

float UBBMGlobalSettings::GetVisualWindowDurationSeconds()
{
	// 1비트 내 4대 비주얼 연출 윈도우로 균등 분할함
	return GetBeatDurationSeconds() * 0.25f;
}

int32 UBBMGlobalSettings::GetArenaTilesPerBeatMultiplier()
{
	const UBBMGlobalSettings* Settings = GetDefault<UBBMGlobalSettings>();
	if (Settings != nullptr)
	{
		return FMath::Max(1, Settings->ArenaTilesPerBeatMultiplier);
	}
	return 2;
}

int32 UBBMGlobalSettings::GetTotalArenaTileCount()
{
	return GetMaxBeatsPerTurn() * GetArenaTilesPerBeatMultiplier();
}

void UBBMGlobalSettings::GetArenaLayoutCounts(int32& OutTotalTiles, int32& OutAllySlots, int32& OutCenterReservedTiles, int32& OutEnemySlots)
{
	OutTotalTiles = GetTotalArenaTileCount();

	const UBBMGlobalSettings* Settings = GetDefault<UBBMGlobalSettings>();
	const int32 RawReserved = (Settings != nullptr) ? FMath::Max(0, Settings->CenterReservedTileCount) : 2;

	if (OutTotalTiles < 2)
	{
		OutAllySlots = OutTotalTiles;
		OutCenterReservedTiles = 0;
		OutEnemySlots = 0;
		return;
	}

	// 총 타일 수와 Min 비교하고 양측 진영 최소 1칸씩(2칸)을 보장함
	const int32 MaxPossibleReserved = FMath::Max(0, OutTotalTiles - 2);
	const int32 ClampedReserved = FMath::Min(RawReserved, FMath::Min(OutTotalTiles, MaxPossibleReserved));
	const int32 SlotsPerLane = (OutTotalTiles - ClampedReserved) / 2;

	OutAllySlots = SlotsPerLane;
	OutEnemySlots = SlotsPerLane;
	// 홀수 남은 1칸이 있으면 중앙 제한 칸에 흡수하여 좌우 대칭과 총 타일 합계를 보존함
	OutCenterReservedTiles = OutTotalTiles - (SlotsPerLane * 2);
}

bool UBBMGlobalSettings::GetCumulativeLitTileRangeForBeat(int32 InBeatIndex, int32& OutStartTileIndex, int32& OutEndTileIndex)
{
	const int32 MaxBeats = GetMaxBeatsPerTurn();
	if (InBeatIndex < 0 || InBeatIndex >= MaxBeats)
	{
		OutStartTileIndex = INDEX_NONE;
		OutEndTileIndex = INDEX_NONE;
		return false;
	}

	const int32 Multiplier = GetArenaTilesPerBeatMultiplier();
	const int32 TotalTiles = MaxBeats * Multiplier;
	const int32 LitCount = (InBeatIndex + 1) * Multiplier;

	OutEndTileIndex = TotalTiles - 1;
	OutStartTileIndex = FMath::Max(0, TotalTiles - LitCount);
	return true;
}
