//Library calls
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <sys/stat.h> 
#include <fcntl.h>
#include <unistd.h> 


// Defining the maximum number of files that can be used
#define MAX_FILES 32

//Function that is used for archiving the files
void archive_files(int file_count, char *files[], const char *output_file) {

    long total_size = 0;
    long file_sizes[MAX_FILES]; 
    int file_perms[MAX_FILES]; 

    // This loop does the validation to ensure the files dont exceed 200MB
    for(int i = 0; i < file_count; i++) {
        struct stat st;
        
        //If it cant find the file it throws an error
        if (stat(files[i], &st) == -1) {
            printf("Hata: %s dosyası bulunamadı veya okunamadı.\n", files[i]);
            exit(EXIT_FAILURE);
        }
        
        file_sizes[i] = st.st_size;
        total_size += st.st_size;
        
        // It captures the files permission by turning it into an octal number
        file_perms[i] = st.st_mode & 0777; 

        if (total_size > 200 * 1024 * 1024) {
            printf("Hata: Giriş dosyalarının toplam boyutu 200 MB'ı geçemez.\n");
            exit(EXIT_FAILURE);
        }

        // ASCII Format Check
        int fd = open(files[i], O_RDONLY);
        if (fd == -1) {
            printf("Hata: %s dosyası açılamadı.\n", files[i]);
            exit(EXIT_FAILURE);
        }

        unsigned char buffer[4096];
        ssize_t bytes_read;

        // This loop checks if any of the content is not in the correct format by checking if its bigger than 127 because more than that is not normal text
        while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0) {
            for (ssize_t j = 0; j < bytes_read; j++) {
                if (buffer[j] > 127) {
                    printf("%s giriş dosyasının formatı uyumsuzdur!\n", files[i]);
                    close(fd);
                    exit(EXIT_FAILURE);
                }
            }
        }
        close(fd);
    }

    // Opens the output file
    int out_fd = open(output_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd == -1) {
        printf("Hata: %s dosyası oluşturulamadı.\n", output_file);
        exit(EXIT_FAILURE);
    }

    // We create an array that is big enough for the maximum 32 files
    char metadata[8192] = ""; 
    
    // Here we format the files in the order of: filename,permissions,size
    for (int i = 0; i < file_count; i++) {
        char temp[512];
        sprintf(temp, "%s,%o,%ld|", files[i], file_perms[i], file_sizes[i]);
        strcat(metadata, temp);
    }
    
    //Write the 10-byte size header, then the metadata
    char size_header[11];
    int metadata_len = strlen(metadata);
    sprintf(size_header, "%010d", metadata_len); 
    
    write(out_fd, size_header, 10);
    write(out_fd, metadata, metadata_len);

    //We append the files
    for (int i = 0; i < file_count; i++) {
        int in_fd = open(files[i], O_RDONLY);
        if (in_fd != -1) {
            unsigned char buffer[4096];
            ssize_t bytes_read;
            
            while ((bytes_read = read(in_fd, buffer, sizeof(buffer))) > 0) {
                write(out_fd, buffer, bytes_read);
            }
            close(in_fd);
        }
    }

    close(out_fd);
    printf("Dosyalar birleştirildi.\n"); 
}

// This function handles the extraction attributes
void extract_archive(const char *archive_file, const char *target_dir) {
    
    // Here we make sure that the target path exists.
    if (strcmp(target_dir, ".") != 0) {
        struct stat st = {0};
        if (stat(target_dir, &st) == -1) {
            if (mkdir(target_dir, 0700) == -1) {
                printf("Hata: %s dizini oluşturulamadı.\n", target_dir);
                exit(EXIT_FAILURE);
            }
        }
    }

    //Opening of the archive file
    int fd = open(archive_file, O_RDONLY);
    if (fd == -1) {
        printf("Arşiv dosyası uygunsuz veya bozuk!\n");
        exit(EXIT_FAILURE);
    }

    // We read the first 10 bytes to determine the metadata size
    char size_buf[11] = {0};
    if (read(fd, size_buf, 10) != 10) {
        printf("Arşiv dosyası uygunsuz veya bozuk!\n");
        close(fd);
        exit(EXIT_FAILURE);
    }
    
    int metadata_size = atoi(size_buf);

    // Now we read the metadata itself
    char metadata[8192];
    if (read(fd, metadata, metadata_size) != metadata_size) {
        printf("Arşiv dosyası uygunsuz veya bozuk!\n");
        close(fd);
        exit(EXIT_FAILURE);
    }
    metadata[metadata_size] = '\0'; 

    //We do parsing and the extraction of the files
    char *file_token = strtok(metadata, "|");
    char extracted_files[MAX_FILES][256];
    int file_count = 0;

    while (file_token != NULL && strlen(file_token) > 0) {
        char filename[256];
        int perms;
        long filesize;

        // Extract "filename,permissions,size"
        sscanf(file_token, "%[^,],%o,%ld", filename, &perms, &filesize);

        // Build the full path
        char filepath[512];
        if (strcmp(target_dir, ".") == 0) {
            snprintf(filepath, sizeof(filepath), "%s", filename);
        } else {
            snprintf(filepath, sizeof(filepath), "%s/%s", target_dir, filename);
        }

        // Open the target file applying its original permissions
        int out_fd = open(filepath, O_WRONLY | O_CREAT | O_TRUNC, perms);
        if (out_fd == -1) {
            printf("Hata: %s dosyası oluşturulamadı.\n", filepath);
            exit(EXIT_FAILURE);
        }

        long bytes_remaining = filesize;
        char buffer[4096];
        
        // Here we run this loop until no bytes are left unarchived
        while (bytes_remaining > 0) {
        size_t to_read = (bytes_remaining < (long)sizeof(buffer)) ? (size_t)bytes_remaining : sizeof(buffer);            ssize_t r = read(fd, buffer, to_read);
            if (r <= 0) break; 
            write(out_fd, buffer, r);
            bytes_remaining -= r;
        }

        close(out_fd);
        strcpy(extracted_files[file_count], filename);
        file_count++;

        file_token = strtok(NULL, "|");
    }

    close(fd);

    if (strcmp(target_dir, ".") == 0) {
        printf("Geçerli dizinde ");
    } else {
        printf("%s dizininde ", target_dir);
    }
    
    for (int i = 0; i < file_count; i++) {
        printf("%s", extracted_files[i]);
        if (i < file_count - 2) {
            printf(", ");
        } else if (i == file_count - 2) {
            printf(" ve "); 
        }
    }
    printf(" dosyaları açıldı.\n");
}

void print_usage() {
    printf("Kullanım:\n");
    printf("  Arşivleme: tarsau -b dosya1.txt dosya2.txt ... [-o arsiv.sau]\n");
    printf("  Açma:      tarsau -a arsiv.sau [hedef_dizin]\n");
}

int main(int argc, char *argv[]) {
    // We check if the argc is less than 3
    if (argc < 3) {
        print_usage();
        return EXIT_FAILURE;
    }

    // If block for the archive mode
    if (strcmp(argv[1], "-b") == 0) {
        char *output_file = "a.sau";
        char *input_files[MAX_FILES];
        int input_count = 0;

        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "-o") == 0) {
                if (i + 1 < argc) {
                    output_file = argv[i + 1];
                    i++;
                } else {
                    printf("Hata: -o parametresinden sonra dosya adı belirtilmedi.\n");
                    return EXIT_FAILURE;
                }
            } else {
                if (input_count < MAX_FILES) {
                    input_files[input_count++] = argv[i];
                } else {
                    printf("Hata: Giriş dosyası sayısı en fazla 32 olabilir.\n");
                    return EXIT_FAILURE;
                }
            }
        }

        if (input_count == 0) {
            printf("Hata: Arşivlenecek giriş dosyası belirtilmedi.\n");
            return EXIT_FAILURE;
        }

        archive_files(input_count, input_files, output_file);
    }

    // If block for the extract mode
    else if (strcmp(argv[1], "-a") == 0) {
        if (argc < 3 || argc > 4) {
            printf("Hata: Eksik veya hatalı argüman.\n");
            print_usage();
            return EXIT_FAILURE;
        }
        
        const char *archive_file = argv[2];
        const char *target_dir = (argc == 4) ? argv[3] : "."; 
        
        const char *dot = strrchr(archive_file, '.');
        if (!dot || strcmp(dot, ".sau") != 0) {
            printf("Arşiv dosyası uygunsuz veya bozuk!\n");
            return EXIT_FAILURE;
        }
        
        extract_archive(archive_file, target_dir);
    }

    // We check the parameters if they are incorrect we throw an error and exit.
    else {
        printf("Hata: Geçersiz parametre '%s'\n", argv[1]);
        print_usage();
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}