#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"

#include "Inv_ItemFragment.generated.h"

class APlayerController;
class UInv_CompositeBase;

// Base 片段结构体
USTRUCT(BlueprintType)
struct FInv_ItemFragment
{
	GENERATED_BODY()

	FInv_ItemFragment() {}
	FInv_ItemFragment(const FInv_ItemFragment&) = default;  //拷贝构造函数
	FInv_ItemFragment& operator=(const FInv_ItemFragment&) = default;       //拷贝赋值运算符
	FInv_ItemFragment(FInv_ItemFragment&&) = default;       //移动构造函数
	FInv_ItemFragment& operator=(FInv_ItemFragment&&) = default;    //移动赋值运算符
	virtual ~FInv_ItemFragment() {}           // 因为要通过父类指针删除子类，所以需要这个析构函数，所以把这五个特殊函数都写上

	FGameplayTag GetFragmentTag() const { return FragmentTag; }
	void SetFragmentTag(FGameplayTag Tag) { FragmentTag = Tag; }
	virtual void Manifest() {}   // Manifest 函数可以在子类中重写，用于在物品生成时执行一些逻辑，比如随机化属性等
	
private:

	UPROPERTY(EditAnywhere, Category = "Inventory", meta = (Categories="FragmentTags")) // 限制了 FragmentTag 只能是 FragmentTags 类别下的标签
	FGameplayTag FragmentTag = FGameplayTag::EmptyTag;
};

/*
 * 可以将自己这个Fragment同化进一个Composite widget中 的片段基类，有 Assimilate 虚函数
 */
class UInv_CompositeBase;
USTRUCT(BlueprintType)
struct FInv_InventoryItemFragment : public FInv_ItemFragment
{
	GENERATED_BODY()

	virtual void Assimilate(UInv_CompositeBase* Composite) const;   // 将此Fragment同化进Composite widget。子类可以重写这个函数来实现自己的同化逻辑
protected:
	bool MatchesWidgetTag(const UInv_CompositeBase* Composite) const;   // 比较此Fragment的Tag和Composite的Tag是否完全匹配
};


// 占用格子的属性片段
USTRUCT(BlueprintType)
struct FInv_GridFragment : public FInv_ItemFragment
{
	GENERATED_BODY()

	FIntPoint GetGridSize() const { return GridSize; }
	void SetGridSize(const FIntPoint& Size) { GridSize = Size; }
	float GetGridPadding() const { return GridPadding; }
	void SetGridPadding(float Padding) { GridPadding = Padding; }

private:

	UPROPERTY(EditAnywhere, Category = "Inventory")
	FIntPoint GridSize{1, 1};

	UPROPERTY(EditAnywhere, Category = "Inventory")
	float GridPadding{0.f}; // 单位应该是像素
	
};

// 图像片段，继承自 FInv_InventoryItemFragment
USTRUCT(BlueprintType)
struct FInv_ImageFragment : public FInv_InventoryItemFragment
{
	GENERATED_BODY()

	UTexture2D* GetIcon() const { return Icon; }
	virtual void Assimilate(UInv_CompositeBase* Composite) const override;

private:

	UPROPERTY(EditAnywhere, Category = "Inventory")
	TObjectPtr<UTexture2D> Icon{nullptr};

	UPROPERTY(EditAnywhere, Category = "Inventory")
	FVector2D IconDimensions{44.f, 44.f};
};

// 文字片段，继承自 FInv_InventoryItemFragment
USTRUCT(BlueprintType)
struct FInv_TextFragment : public FInv_InventoryItemFragment
{
	GENERATED_BODY()

	FText GetText() const { return FragmentText; }
	void SetText(const FText& Text) { FragmentText = Text; }
	virtual void Assimilate(UInv_CompositeBase* Composite) const override;

private:

	UPROPERTY(EditAnywhere, Category = "Inventory")
	FText FragmentText;
};


// 标签和数值片段，继承自 FInv_InventoryItemFragment。有显示和关闭标签和数值的选项
USTRUCT(BlueprintType)
struct FInv_LabeledNumberFragment : public FInv_InventoryItemFragment
{
	GENERATED_BODY()

	virtual void Assimilate(UInv_CompositeBase* Composite) const override;
	virtual void Manifest() override;  // 其实就干了一件事，就是随机化数值
	float GetValue() const { return Value; }

	// 只在第一次 Manifest 时随机化数值，丢弃后再 Manifest 时不再随机化
	bool bRandomizeOnManifest{true};

private:

	UPROPERTY(EditAnywhere, Category = "Inventory")
	FText Text_Label{};

	UPROPERTY(EditAnywhere, Category = "Inventory")  // 怎么rand没用呢？
	float Value{0.f};

	UPROPERTY(EditAnywhere, Category = "Inventory")
	float Min{0};

	UPROPERTY(EditAnywhere, Category = "Inventory")
	float Max{0};
	
	UPROPERTY(EditAnywhere, Category = "Inventory")
	bool bCollapseLabel{false};

	UPROPERTY(EditAnywhere, Category = "Inventory")
	bool bCollapseValue{false};

	UPROPERTY(EditAnywhere, Category = "Inventory")
	int32 MinFractionalDigits{1};  // 最小小数位数，默认1
	
	UPROPERTY(EditAnywhere, Category = "Inventory")
	int32 MaxFractionalDigits{1};
};

//堆叠数量片段
USTRUCT(BlueprintType)
struct FInv_StackableFragment : public FInv_ItemFragment
{
	GENERATED_BODY()

	int32 GetMaxStackSize() const { return MaxStackSize; }
	int32 GetStackCount() const { return StackCount; }
	void SetStackCount(int32 Count) { StackCount = Count; }

private:

	UPROPERTY(EditAnywhere, Category = "Inventory")
	int32 MaxStackSize{1};        // 最大堆叠数量，默认1

	UPROPERTY(EditAnywhere, Category = "Inventory")
	int32 StackCount{1};         // 这堆一共有多少个
};


// 继承自 FInv_LabeledNumberFragment 的片段

USTRUCT(BlueprintType)
struct FInv_ConsumeModifier : public FInv_LabeledNumberFragment
{
	GENERATED_BODY()

	virtual void OnConsume(APlayerController* PC) {}
};

// 可消耗片段，继承自 FInv_InventoryItemFragment
USTRUCT(BlueprintType)
struct FInv_ConsumableFragment : public FInv_InventoryItemFragment
{
	GENERATED_BODY()

	virtual void OnConsume(APlayerController* PC);       // 利用多态调用子类函数
	virtual void Assimilate(UInv_CompositeBase* Composite) const override;
	virtual void Manifest() override;
private:

	// 类似Composite模式，调用Fragment的 OnConsume 函数实际上是调用所有的 ConsumeModifiers 的 OnConsume 函数
	UPROPERTY(EditAnywhere, Category = "Inventory", meta = (ExcludeBaseStruct))
	TArray<TInstancedStruct<FInv_ConsumeModifier>> ConsumeModifiers;     // 消耗时的修改器数组，实例化数组，包含了消耗物品时的各种效果，比如回复生命值、增加魔法值等
};

// 继承自 FInv_ConsumeModifier 的片段，其数值继承自 FInv_LabeledNumberFragment
USTRUCT(BlueprintType)
struct FInv_HealthPotionFragment : public FInv_ConsumeModifier
{
	GENERATED_BODY()

	virtual void OnConsume(APlayerController* PC) override;
};

// 继承自 FInv_ConsumeModifier 的片段
USTRUCT(BlueprintType)
struct FInv_ManaPotionFragment : public FInv_ConsumeModifier
{
	GENERATED_BODY()

	virtual void OnConsume(APlayerController* PC) override;
};


// 装备片段
//

USTRUCT(BlueprintType)
struct FInv_EquipModifier : public FInv_LabeledNumberFragment
{
	GENERATED_BODY()

	virtual void OnEquip(APlayerController* PC) {}
	virtual void OnUnequip(APlayerController* PC) {}
};

USTRUCT(BlueprintType)
struct FInv_StrengthModifier : public FInv_EquipModifier
{
	GENERATED_BODY()

	virtual void OnEquip(APlayerController* PC) override;
	virtual void OnUnequip(APlayerController* PC) override;
};

USTRUCT(BlueprintType)
struct FInv_ArmorModifier : public FInv_EquipModifier
{
	GENERATED_BODY()

	virtual void OnEquip(APlayerController* PC) override;
	virtual void OnUnequip(APlayerController* PC) override;
};

USTRUCT(BlueprintType)
struct FInv_DamageModifier : public FInv_EquipModifier
{
	GENERATED_BODY()

	virtual void OnEquip(APlayerController* PC) override;
	virtual void OnUnequip(APlayerController* PC) override;
};

class AInv_EquipActor;

USTRUCT(BlueprintType)
struct FInv_EquipmentFragment : public FInv_InventoryItemFragment
{
	GENERATED_BODY()

	bool bEquipped{false};
	void OnEquip(APlayerController* PC);   // 类似复合模式，调用Fragment的 OnEquip 函数实际上是调用所有的 EquipModifiers 的 OnEquip 函数
	void OnUnequip(APlayerController* PC);
	virtual void Assimilate(UInv_CompositeBase* Composite) const override;
	virtual void Manifest() override;

	AInv_EquipActor* SpawnAttachedActor(USkeletalMeshComponent* AttachMesh) const;  // 生成并附加装备Actor
	void DestroyAttachedActor() const;
	FGameplayTag GetEquipmentType() const { return EquipmentType; }
	void SetEquippedActor(AInv_EquipActor* EquipActor);
	
private:

	UPROPERTY(EditAnywhere, Category = "Inventory")
	TArray<TInstancedStruct<FInv_EquipModifier>> EquipModifiers;           // 类似 ConsumableModifiers，包含了装备时的各种效果，比如增加力量、增加护甲等
	
	UPROPERTY(EditAnywhere, Category = "Inventory")
	TSubclassOf<AInv_EquipActor> EquipActorClass = nullptr;    // 装备时生成的Actor类

	TWeakObjectPtr<AInv_EquipActor> EquippedActor = nullptr;   // 弱指针，不需要UPROPERTY，因为 TWeakObjectPtr 本身不持有对象的所有权，仅存储弱引用，GC 系统会忽略它。

	UPROPERTY(EditAnywhere, Category = "Inventory")
	FName SocketAttachPoint{NAME_None};        // 装备时附加到角色骨骼的插槽名称

	UPROPERTY(EditAnywhere, Category = "Inventory")
	FGameplayTag EquipmentType = FGameplayTag::EmptyTag;
};
