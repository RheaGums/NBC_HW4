//PawnCharacter.cpp
#include "PawnCharacter.h"
#include "EnhancedInputSubsystems.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "EnhancedInputComponent.h"

APawnCharacter::APawnCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    CapsuleComp = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleComp"));
    SetRootComponent(CapsuleComp);
    CapsuleComp->SetSimulatePhysics(false);
    
    // 충돌 프리셋 설정
    CapsuleComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    CapsuleComp->SetCollisionProfileName(TEXT("Pawn"));
    
    // [수정] 자기 자신과 카메라가 꼬이지 않도록 Visibility는 무시(Ignore)하고 
    // 일반적인 지형 충돌 채널(WorldStatic, WorldDynamic)에 Block 되도록 설정하는 게 안전합니다.
    CapsuleComp->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    CapsuleComp->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    CapsuleComp->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
    
    SkeletalMeshComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMeshComp"));
    SkeletalMeshComp->SetupAttachment(CapsuleComp);
    SkeletalMeshComp->SetSimulatePhysics(false);
    
    SpringArmComp = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArmComp"));
    SpringArmComp->SetupAttachment(CapsuleComp);
    SpringArmComp->bUsePawnControlRotation = false;
    SpringArmComp->TargetArmLength = 350.0f;
    // 카메라 지지대가 캐릭터와 부딪혀서 튕기는 걸 방지
    SpringArmComp->bDoCollisionTest = false; 
    
    CameraComp = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComp"));
    CameraComp->SetupAttachment(SpringArmComp, USpringArmComponent::SocketName);
    
    InputMappingContext = nullptr;
    MoveAction = nullptr;
    LookAction = nullptr;
    UpDownAction = nullptr;
    RollAction = nullptr;
    ToggleGravityAction = nullptr;
    
    MoveSpeed = 400.0f;
    UpDownInput = 0.0f;
    RollInput = 0.0f;
    LookSensitivity = 1.0f;
    FallVelocity = 0.0f;
    CurrentSpeed = 0.0f;
    Gravity = -980.0f;
    bIsGrounded = false;
    bIsGravityEnabled = true;
}

void APawnCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
    {
       if (UEnhancedInputLocalPlayerSubsystem* Subsystem = PlayerController->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
       {
          if (InputMappingContext)
          {
             Subsystem->AddMappingContext(InputMappingContext, 0);
          }
       }
    }
}

void APawnCharacter::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    
    LineTrace();

    // 1. 속도 제어
    if (bIsGravityEnabled && bIsGrounded)
    {
       CurrentSpeed = MoveSpeed;
    }
    else
    {
       CurrentSpeed = MoveSpeed * 0.4f;
    }

    // 2. 중력 및 낙하 처리 구조 정상화 (꼬인 괄호 해결)
    if (!bIsGravityEnabled)
    {
       // 무중력 상태
       FallVelocity = 0.0f;
    }
    else if (bIsGrounded)
    {
       // 중력 ON + 지상 상태
       FallVelocity = 0.0f;
    }
    else 
    {
       // 중력 ON + 공중 낙하 상태 (Z축 1000에서 시작하면 여기를 탑니다)
       FallVelocity += Gravity * DeltaTime;
       FallVelocity = FMath::Clamp(FallVelocity, -1500.0f, 1000.0f);
       
       // 실제로 아래로 떨어뜨리는 이동 함수
       AddActorWorldOffset(FVector(0.0f, 0.0f, FallVelocity * DeltaTime), true, nullptr);
    }
    
    // 🔍 [디버깅용 실시간 스크린 로그] 좌측 상단에 실시간 변수 상태가 찍힙니다.
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(1, 0.0f, FColor::Cyan, FString::Printf(TEXT("중력 상태 (F키): %s"), bIsGravityEnabled ? TEXT("ON") : TEXT("OFF")));
        GEngine->AddOnScreenDebugMessage(2, 0.0f, bIsGrounded ? FColor::Green : FColor::Red, FString::Printf(TEXT("지면 착지 여부: %s"), bIsGrounded ? TEXT("TRUE (땅)") : TEXT("FALSE (공중)")));
        GEngine->AddOnScreenDebugMessage(3, 0.0f, FColor::Yellow, FString::Printf(TEXT("현재 낙하 속도 (FallVelocity): %.2f"), FallVelocity));
        GEngine->AddOnScreenDebugMessage(4, 0.0f, FColor::White, FString::Printf(TEXT("캐릭터 현재 Z 높이: %.2f"), GetActorLocation().Z));
    }
    
    // 이동 조작 구간
    if (!FMath::IsNearlyZero(MoveInput.X))
    {
       AddActorLocalOffset(FVector(1.0f, 0.0f, 0.0f) * MoveInput.X * CurrentSpeed * DeltaTime, true, nullptr);
    }
    if (!FMath::IsNearlyZero(MoveInput.Y))
    {
       AddActorLocalOffset(FVector(0.0f, 1.0f, 0.0f) * MoveInput.Y * CurrentSpeed * DeltaTime, true, nullptr);
    }
    if (!FMath::IsNearlyZero(UpDownInput))
    {
       AddActorLocalOffset(FVector(0.0f, 0.0f, 1.0f) * UpDownInput * CurrentSpeed * DeltaTime, true, nullptr);
    }
    if (!FMath::IsNearlyZero(RollInput))
    {
       AddActorLocalRotation(FRotator(0.0f, 0.0f, RollInput * LookSensitivity * DeltaTime * 50.0f)); 
    }
}

void APawnCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent))
    {
       if (MoveAction)
       {
          EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APawnCharacter::Move);
          EnhancedInput->BindAction(MoveAction, ETriggerEvent::Completed, this, &APawnCharacter::StopMove);
       }
       if (LookAction)
       {
          EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &APawnCharacter::Look);
       }
       if (UpDownAction)
       {
          EnhancedInput->BindAction(UpDownAction, ETriggerEvent::Triggered, this, &APawnCharacter::UpDown);
          EnhancedInput->BindAction(UpDownAction, ETriggerEvent::Completed, this, &APawnCharacter::StopMove);
       }
       if (RollAction)
       {
          EnhancedInput->BindAction(RollAction, ETriggerEvent::Triggered, this, &APawnCharacter::Roll);
          EnhancedInput->BindAction(RollAction, ETriggerEvent::Completed, this, &APawnCharacter::StopRoll);
       }
       if (ToggleGravityAction)
       {
          EnhancedInput->BindAction(ToggleGravityAction, ETriggerEvent::Started, this, &APawnCharacter::ToggleGravity);
       }
    }
}

void APawnCharacter::Move(const FInputActionValue& value)
{
    MoveInput = value.Get<FVector2D>();
}

void APawnCharacter::Look(const FInputActionValue& value)
{
    FVector2D LookInput = value.Get<FVector2D>();
    float Dt = GetWorld()->GetDeltaSeconds();
    float Pitch = LookInput.Y * LookSensitivity * Dt * 50.0f;
    float Yaw = LookInput.X * LookSensitivity * Dt * 50.0f;
    
    AddActorLocalRotation(FRotator(Pitch, Yaw, 0.0f));
}

void APawnCharacter::UpDown(const FInputActionValue& value)
{
    UpDownInput = value.Get<float>();
}

void APawnCharacter::Roll(const FInputActionValue& value)
{
    RollInput = value.Get<float>();
}

void APawnCharacter::StopMove(const FInputActionValue& value)
{
    MoveInput = FVector2D::ZeroVector;
    UpDownInput = 0.0f;
}

void APawnCharacter::StopRoll(const FInputActionValue& value)
{
    RollInput = 0.0f;
}

void APawnCharacter::ToggleGravity(const FInputActionValue& value)
{
    bIsGravityEnabled = !bIsGravityEnabled;
    
    if (!bIsGravityEnabled)
    {
       FallVelocity = 0.0f;
    }
    
    UE_LOG(LogTemp, Warning, TEXT("중력 모드 변경 -> %s"), bIsGravityEnabled ? TEXT("ON (보행 모드)") : TEXT("OFF (비행 모드)"));
}

void APawnCharacter::LineTrace()
{
    FHitResult Hit;
    FVector StartTrace = GetActorLocation();
    
    // [수정] 감지 거리는 발밑 15cm 정도로 깔끔하게 쏩니다. 
    // 지형 레이트레이싱은 여전히 ECC_Visibility 채널을 사용해 바닥 스태틱 메쉬를 감지합니다.
    FVector EndTrace = StartTrace + FVector(0.0f, 0.0f, -(CapsuleComp->GetScaledCapsuleHalfHeight() + 15.0f));
    
    bIsGrounded = GetWorld()->LineTraceSingleByChannel(Hit, StartTrace, EndTrace, ECC_Visibility);
}