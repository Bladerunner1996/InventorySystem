// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Inv_CompositeBase.generated.h"

/**
 * 复合组件的基类，所有复合组件都继承自这个类。
 */
UCLASS()
class INVENTORY_API UInv_CompositeBase : public UUserWidget
{
	GENERATED_BODY()

public:
	FGameplayTag GetFragmentTag() const { return FragmentTag; }
	void SetFragmentTag(const FGameplayTag& Tag) { FragmentTag = Tag; }

	virtual void Collapse();
	void Expand();

	using FuncType = TFunction<void(UInv_CompositeBase*)>;   // FuncType 是一个别名 TFunction<void(UInv_CompositeBase*)>，表示一个函数的类型，接受一个 UInv_CompositeBase* 参数并返回 void类型。
	virtual void ApplyFunction(FuncType Function) {}    // Function是FuncType类型的函数，接受一个 UInv_CompositeBase* 参数并返回 void类型。
	
private:

	UPROPERTY(EditAnywhere, Category = "Inventory")
	FGameplayTag FragmentTag;
};
