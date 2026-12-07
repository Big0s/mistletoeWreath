#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Templates/SubclassOf.h"
#include "UObject/Class.h"
#include "UObject/EnumProperty.h"
#include "UObject/ObjectPtr.h"
#include "UObject/UnrealType.h"

/**
 * Test-only helpers. The FactoryGame module in the editor project consists of generated stubs, so static
 * getters such as UFGRecipe::GetRelevantEvents return defaults. These helpers read the backing UPROPERTY
 * fields straight from the class default object instead.
 */
namespace MWTestReflection
{
	namespace Private
	{
		/** Fallback for plain value types: the property kind cannot be checked, the exact size is checked by the caller. */
		template <typename T>
		struct TPropertyMatcher
		{
			static bool Matches(const FProperty* Property)
			{
				if constexpr (requires { T::StaticStruct(); })
				{
					// Reflected USTRUCT value type.
					const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
					return StructProperty && StructProperty->Struct == T::StaticStruct();
				}
				else
				{
					if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
					{
						// A bitfield bool does not occupy sizeof(bool) bytes in the container.
						return BoolProperty->IsNativeBool();
					}
					return !Property->IsA<FArrayProperty>()
						&& !Property->IsA<FObjectPropertyBase>()
						&& !Property->IsA<FStructProperty>();
				}
			}
		};

		template <typename TObject>
		bool MatchesObjectProperty(const FProperty* Property)
		{
			const FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property);
			return ObjectProperty
				&& !Property->IsA<FClassProperty>()
				&& ObjectProperty->PropertyClass
				&& ObjectProperty->PropertyClass->IsChildOf(TObject::StaticClass());
		}

		template <typename TObject>
		struct TPropertyMatcher<TObject*>
		{
			static bool Matches(const FProperty* Property) { return MatchesObjectProperty<TObject>(Property); }
		};

		template <typename TObject>
		struct TPropertyMatcher<TObjectPtr<TObject>>
		{
			static bool Matches(const FProperty* Property) { return MatchesObjectProperty<TObject>(Property); }
		};

		template <typename TBase>
		struct TPropertyMatcher<TSoftClassPtr<TBase>>
		{
			static bool Matches(const FProperty* Property)
			{
				const FSoftClassProperty* SoftClassProperty = CastField<FSoftClassProperty>(Property);
				return SoftClassProperty && SoftClassProperty->MetaClass && SoftClassProperty->MetaClass->IsChildOf(TBase::StaticClass());
			}
		};

		template <typename TBase>
		struct TPropertyMatcher<TSubclassOf<TBase>>
		{
			static bool Matches(const FProperty* Property)
			{
				const FClassProperty* ClassProperty = CastField<FClassProperty>(Property);
				return ClassProperty && ClassProperty->MetaClass && ClassProperty->MetaClass->IsChildOf(TBase::StaticClass());
			}
		};

		template <typename TElement>
		struct TPropertyMatcher<TArray<TElement>>
		{
			static bool Matches(const FProperty* Property)
			{
				const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property);
				if (!ArrayProperty || !ArrayProperty->Inner || ArrayProperty->Inner->GetSize() != sizeof(TElement))
				{
					return false;
				}

				if constexpr (TIsEnum<TElement>::Value)
				{
					// Enum elements must be backed by an enum property (or a byte property carrying a UEnum).
					if (const FByteProperty* ByteInner = CastField<FByteProperty>(ArrayProperty->Inner))
					{
						return ByteInner->Enum != nullptr;
					}
					return ArrayProperty->Inner->IsA<FEnumProperty>();
				}
				else
				{
					return TPropertyMatcher<TElement>::Matches(ArrayProperty->Inner);
				}
			}
		};
	}

	/**
	 * Copies the value of the property named PropertyName from Object (an instance of Class or a subclass) into OutValue.
	 * Reports a test error naming the field (and returns false) if it is missing, is a static array,
	 * or its property kind/size does not match T.
	 */
	template <typename T>
	bool ReadObjectField(FAutomationTestBase& Test, const UObject* Object, const TCHAR* PropertyName, T& OutValue)
	{
		if (!Object)
		{
			Test.AddError(FString::Printf(TEXT("Cannot read field '%s': object is null"), PropertyName));
			return false;
		}

		const UClass* Class = Object->GetClass();
		const FProperty* Property = FindFProperty<FProperty>(Class, PropertyName);
		if (!Property)
		{
			Test.AddError(FString::Printf(TEXT("Field '%s' not found on class %s"), PropertyName, *Class->GetName()));
			return false;
		}

		// GetSize() == ElementSize * ArrayDim, so requiring both to equal sizeof(T) rejects static-array properties
		// and guarantees CopyCompleteValue cannot overrun OutValue.
		if (Property->GetElementSize() != sizeof(T)
			|| Property->GetSize() != sizeof(T)
			|| !Private::TPropertyMatcher<T>::Matches(Property))
		{
			Test.AddError(FString::Printf(
				TEXT("Field '%s' on class %s has an unexpected type (%s)"),
				PropertyName,
				*Class->GetName(),
				*Property->GetCPPType()));
			return false;
		}

		Property->CopyCompleteValue(&OutValue, Property->ContainerPtrToValuePtr<void>(Object));
		return true;
	}

	/** Same as ReadObjectField, reading from the class default object of Class. */
	template <typename T>
	bool ReadCDOField(FAutomationTestBase& Test, const UClass* Class, const TCHAR* PropertyName, T& OutValue)
	{
		if (!Class)
		{
			Test.AddError(FString::Printf(TEXT("Cannot read field '%s': class is null"), PropertyName));
			return false;
		}

		const UObject* CDO = Class->GetDefaultObject();
		if (!CDO)
		{
			Test.AddError(FString::Printf(TEXT("Class %s has no CDO"), *Class->GetName()));
			return false;
		}

		return ReadObjectField(Test, CDO, PropertyName, OutValue);
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
