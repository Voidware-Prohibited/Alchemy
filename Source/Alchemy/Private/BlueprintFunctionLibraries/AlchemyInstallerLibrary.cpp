// Fill out your copyright notice in the Description page of Project Settings.

#include "BlueprintFunctionLibraries/AlchemyInstallerLibrary.h"
#include "Misc/SecureHash.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"

void UAlchemyInstallerLibrary::CopyGameFiles(FString Source, FString Destination) {
    AsyncTask(ENamedThreads::AnyBackgroundHiPriTask, [Source, Destination]() {
        IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
        // Use PlatformFile.CopyDirectoryTree for folder structure
        bool bSuccess = PlatformFile.CopyDirectoryTree(*Destination, *Source, true);
        
        AsyncTask(ENamedThreads::GameThread, [bSuccess]() {
            // Update UMG ProgressBar via Event Dispatcher
        });
    });
}


FString UAlchemyInstallerLibrary::CalculatePakHash(FString FilePath) {
    IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
    TUniquePtr<IFileHandle> FileHandle(PlatformFile.OpenRead(*FilePath));

    if (!FileHandle)
    {
        return FString();
    }

    FMD5 MD5Gen;
    uint8 Buffer[8192]; // 8KB Chunk size
    int64 FileSize = FileHandle->Size();
    int64 TotalRead = 0;

    while (TotalRead < FileSize)
    {
        int64 BytesToRead = FMath::Min(8192LL, FileSize - TotalRead);
        if (FileHandle->Read(Buffer, BytesToRead))
        {
            MD5Gen.Update(Buffer, BytesToRead);
            TotalRead += BytesToRead;
        }
        else
        {
            break; // Read error
        }
    }

    uint8 Hash[16];
    MD5Gen.Final(Hash);

    // Convert binary hash to hex string
    FString HashString = "";
    for (int32 i = 0; i < 16; ++i)
    {
        HashString += FString::Printf(TEXT("%02x"), Hash[i]);
    }
    return HashString;
}
