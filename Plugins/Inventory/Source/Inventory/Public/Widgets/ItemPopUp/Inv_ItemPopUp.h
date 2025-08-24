// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Inv_ItemPopUp.generated.h"

class UEditableText;
class UButton;
class USlider;
class UTextBlock;
class USizeBox;

// button上的委托，InventoryGrid会绑定这些委托来处理右键菜单的操作，widget类只负责广播委托
DECLARE_DYNAMIC_DELEGATE_TwoParams(FPopUpMenuSplit, int32, SplitAmount, int32, Index);
DECLARE_DYNAMIC_DELEGATE_OneParam(FPopUpMenuDrop, int32, Index);
DECLARE_DYNAMIC_DELEGATE_OneParam(FPopUpMenuConsume, int32, Index);

/**
 *  右键item菜单
 */
UCLASS()
class INVENTORY_API UInv_ItemPopUp : public UUserWidget
{
	GENERATED_BODY()
public:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;  // 鼠标离开时销毁菜单，注意手动把弱指针置空，防止悬挂指针
	
	FPopUpMenuSplit OnSplit;
	FPopUpMenuDrop OnDrop;
	FPopUpMenuConsume OnConsume;

	int32 GetSplitAmount() const;
	void CollapseSplitButton() const;   // 如果不能分割物品，则隐藏分割按钮
	void DisableSplitButton() const;
	void CollapseConsumeButton() const;  // 如果不能消耗物品，则隐藏消耗按钮
	void SetSliderParams(const float Max, const float Value) const;  // 设置滑块的最大值和当前值
	FVector2D GetBoxSize() const;
	void SetGridIndex(int32 Index) { GridIndex = Index; }
	int32 GetGridIndex() const { return GridIndex; }
	
private:

	// 一些按键
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button_Split;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button_Drop;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button_Consume;
	// 滑块和文本
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> Slider_Split;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Text_SplitAmount;
	
	// 绑到根SizeBox上
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> SizeBox_Root;

	int32 GridIndex{INDEX_NONE};

	// 回调
	UFUNCTION()
	void SplitButtonClicked();
	UFUNCTION()
	void DropButtonClicked();
	UFUNCTION()
	void ConsumeButtonClicked();
	UFUNCTION()
	void SliderValueChanged(float Value);
	
};