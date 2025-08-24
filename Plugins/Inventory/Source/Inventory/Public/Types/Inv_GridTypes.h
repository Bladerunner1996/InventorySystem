#pragma once

#include "Inv_GridTypes.generated.h"

class UInv_InventoryItem;

UENUM(BlueprintType)
enum class EInv_ItemCategory : uint8
{
	Equippable,
	Consumable,
	Craftable,
	None
};

// 每个格子的可用性
USTRUCT()
struct FInv_SlotAvailability
{
	GENERATED_BODY()

	FInv_SlotAvailability() {}
	FInv_SlotAvailability(int32 ItemIndex, int32 Room, bool bHasItem) : Index(ItemIndex), AmountToFill(Room), bItemAtIndex(bHasItem) {}

	int32 Index{INDEX_NONE};  // 格子索引，初始-1
	int32 AmountToFill{0};  // 该格子可以填充的空间
	bool bItemAtIndex{false};  // 该格子是否有物品
};

// 一个物品在格子中的可用信息
USTRUCT()
struct FInv_SlotAvailabilityResult
{
	GENERATED_BODY()

	FInv_SlotAvailabilityResult() {}

	TWeakObjectPtr<UInv_InventoryItem> Item; // 为什么是 TWeakObjectPtr？ 这个指针是为了检测是否已经有 此类 item 在格子中
	int32 TotalRoomToFill{0};   // 可填充的总空间
	int32 Remainder{0};   // 剩余多少无法装下
	bool bStackable{false};  // 是否可以堆叠
	TArray<FInv_SlotAvailability> SlotAvailabilities;   // 需要更改的格子列表
};


// 网格格子四个象限,用于确定鼠标当前处在哪个象限
UENUM(BlueprintType)
enum class EInv_TileQuadrant : uint8
{
	TopLeft,
	TopRight,
	BottomLeft,
	BottomRight,
	None
};

// 包含鼠标悬停时Tile坐标、索引和象限信息
USTRUCT(BlueprintType)
struct FInv_TileParameters
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Inventory")
	FIntPoint TileCoordinats{};        // Tile坐标，表示鼠标所在的格子位置

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Inventory")
	int32 TileIndex{INDEX_NONE};     // 格子索引

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Inventory")
	EInv_TileQuadrant TileQuadrant{EInv_TileQuadrant::None};   // 鼠标所在的象限
};

// 比较两个 FInv_TileParameters 结构体是否相等
inline bool operator==(const FInv_TileParameters& A, const FInv_TileParameters& B)
{
	return A.TileCoordinats == B.TileCoordinats && A.TileIndex == B.TileIndex && A.TileQuadrant == B.TileQuadrant;
}


// 查询结果结构体，用于检查 1.鼠标悬停位置是否有空间  2. 是否有单个物品可以交换  3.单个物品的左上角索引
USTRUCT()
struct FInv_SpaceQueryResult
{
	GENERATED_BODY()

	// True if the space queried has no items in it
	bool bHasSpace{false};

	// 指向这个范围内的单个物品的弱指针
	TWeakObjectPtr<UInv_InventoryItem> ValidItem = nullptr;

	// 单个物品的左上角索引
	int32 UpperLeftIndex{INDEX_NONE};
};