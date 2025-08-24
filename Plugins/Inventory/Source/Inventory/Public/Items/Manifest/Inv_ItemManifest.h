#pragma once

#include "CoreMinimal.h"
#include "Types/Inv_GridTypes.h"
#include "StructUtils/InstancedStruct.h"   // 实例化结构体，还要在 .Build.cs 中添加 "StructUtils" 模块依赖
#include "GameplayTagContainer.h"
#include "Inv_ItemManifest.generated.h"


class UInv_CompositeBase;
struct FInv_ItemFragment;
class UInv_InventoryItem;


/*
 * Manifest （清单）是一个描述物品的结构体，它定义了物品的类别和创建实例的方法。 A set of properties。
 * 这个结构体存在于ItemComponent.h中，作为可拾取物品的元数据。也存在于 InventoryItem.h 中，用于利用这个结构体创建一个库存实例
 */
USTRUCT(BlueprintType)
struct INVENTORY_API FInv_ItemManifest       // INVENTORY_API is a macro that exports the struct for use in other modules
{
	GENERATED_BODY()

	UInv_InventoryItem* Manifest(UObject* NewOuter);  // 创建一个InventoryItem实例
	EInv_ItemCategory GetItemCategory() const { return ItemCategory; }  // 获取物品类别
	FGameplayTag GetItemTag() const { return ItemTag; }  // 获取物品类型
	void AssimilateInventoryFragments(UInv_CompositeBase* Composite) const;  // 将物品所有的Inventory fragment应用到一个Composite widget

	template<typename T> requires std::derived_from<T, FInv_ItemFragment>
	const T* GetFragmentOfTypeWithTag(const FGameplayTag& FragmentTag) const;

	template<typename T> requires std::derived_from<T, FInv_ItemFragment>
	const T* GetFragmentOfType() const;   // 获取指定类型的Fragment，返回const指针（比如获取stackableFragment）

	template<typename T> requires std::derived_from<T, FInv_ItemFragment>
	T* GetFragmentOfTypeMutable();

	template<typename T> requires std::derived_from<T, FInv_ItemFragment>
	TArray<const T*> GetAllFragmentsOfType() const;

	void SpawnPickupActor(const UObject* WorldContextObject, const FVector& SpawnLocation, const FRotator& SpawnRotation); // 在指定位置和旋转生成一个拾取物品的Actor

private:

	UPROPERTY(EditAnywhere, Category = "Inventory", meta = (ExcludeBaseStruct))   // 排除基础结构体，避免重复
	TArray<TInstancedStruct<FInv_ItemFragment>> Fragments;  // 物品fragment数组，包含了物品的各种属性和功能

	UPROPERTY(EditAnywhere, Category = "Inventory")
	EInv_ItemCategory ItemCategory{EInv_ItemCategory::None};  // 物品类别

	UPROPERTY(EditAnywhere, Category = "Inventory", meta = (Categories = "GameItems"))
	FGameplayTag ItemTag;            // 可以通过tag精确寻找 fragment

	UPROPERTY(EditAnywhere, Category = "Inventory")
	TSubclassOf<AActor> PickupActorClass;       // 丢弃的actor类（通常为这个ItemManifest所属的ItemComponent所属的Actor类）

	void ClearFragments(); //
};

// 模版的实现需要放在头文件中，因为编译器需要在使用时看到完整的定义
// 作用是 获取指定类型 且相同Tag的 Fragment
template<typename T> requires std::derived_from<T, FInv_ItemFragment>            // c++20 的概念约束，确保 T 是 FInv_ItemFragment 的派生类
const T* FInv_ItemManifest::GetFragmentOfTypeWithTag(const FGameplayTag& FragmentTag) const
{
	for (const TInstancedStruct<FInv_ItemFragment>& Fragment : Fragments)
	{
		if (const T* FragmentPtr = Fragment.GetPtr<T>()) // 尝试将实例化结构体 Fragment 转换为 T 类型的结构体指针
		{
			if (!FragmentPtr->GetFragmentTag().MatchesTagExact(FragmentTag)) continue;  // 如果fragment标签不匹配，则跳过
			
			return FragmentPtr;
		}
	}
	return nullptr;
}

template <typename T> requires std::derived_from<T, FInv_ItemFragment>
const T* FInv_ItemManifest::GetFragmentOfType() const
{
	for (const TInstancedStruct<FInv_ItemFragment>& Fragment : Fragments)
	{
		if (const T* FragmentPtr = Fragment.GetPtr<T>()) // 尝试将实例化结构体 Fragment 转换为 T 类型的结构体指针
		{
			return FragmentPtr;
		}
	}
	return nullptr;
}

// 基本上是上面两个函数的变体，返回一个Mutable指针
template <typename T> requires std::derived_from<T, FInv_ItemFragment>
T* FInv_ItemManifest::GetFragmentOfTypeMutable()
{
	for (TInstancedStruct<FInv_ItemFragment>& Fragment : Fragments)
	{
		if (T* FragmentPtr = Fragment.GetMutablePtr<T>()) // GetPtr会返回 const T*，GetMutablePtr会返回 T*
		{
			return FragmentPtr;
		}
	}
	return nullptr;
}

template <typename T> requires std::derived_from<T, FInv_ItemFragment>
TArray<const T*> FInv_ItemManifest::GetAllFragmentsOfType() const
{
	TArray<const T*> Result;
	for (const TInstancedStruct<FInv_ItemFragment>& Fragment : Fragments)
	{
		if (const T* FragmentPtr = Fragment.GetPtr<T>())
		{
			Result.Add(FragmentPtr);
		}
	}
	return Result;
}

