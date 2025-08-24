// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Items/Manifest/Inv_ItemManifest.h"
#include "Inv_InventoryItem.generated.h"

/**
 *  存储世界中actor的物品信息的一个类，用于FastArray，包含一个 物品清单（Manifest）
 */
UCLASS()
class INVENTORY_API UInv_InventoryItem : public UObject
{
	GENERATED_BODY()
public:
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool IsSupportedForNetworking() const override {return true;}   // 使与可复制的子对象列表兼容

	void SetItemManifest(const FInv_ItemManifest& Manifest);
	const FInv_ItemManifest& GetItemManifest() const { return ItemManifest.Get<FInv_ItemManifest>(); }
	FInv_ItemManifest& GetItemManifestMutable() { return ItemManifest.GetMutable<FInv_ItemManifest>(); }
	bool IsStackable() const;
	bool IsConsumable() const;
	int32 GetTotalStackCount() const { return TotalStackCount; }
	void SetTotalStackCount(int32 Count) { TotalStackCount = Count; }

private:

	// 实例化结构体，允许在运行时创建和修改结构体实例，允许结构体和owner一起实例化
	UPROPERTY(Replicated, VisibleAnywhere, meta = (BaseStruct = "/Script/Inventory.Inv_ItemManifest"))   // 指定仅能从 Inv_ItemManifest 和其子类 继承。如果不指定，则是从所有instanced structs继承。
	FInstancedStruct ItemManifest;

	UPROPERTY(Replicated)
	int32 TotalStackCount{0};   // Inventory Grids 中总的item数量？
};


//类外的函数模板定义，只要包含这个头文件，就可以使用这个函数模板
//作用是从 UInv_InventoryItem 中获取Manifest-->获取指定Tag类型的 Fragment
template <typename FragmentType>
const FragmentType* GetFragment(const UInv_InventoryItem* Item, const FGameplayTag& Tag)
{
	if (!IsValid(Item)) return nullptr;

	const FInv_ItemManifest& Manifest = Item->GetItemManifest();
	return Manifest.GetFragmentOfTypeWithTag<FragmentType>(Tag);
}
