// Fill out your copyright notice in the Description page of Project Settings.


#include "MyGameMode.h"
#include "PawnCharacter.h"

AMyGameMode::AMyGameMode()
{	
	DefaultPawnClass = APawnCharacter::StaticClass();
	
}
