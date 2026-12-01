#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "User/md5.h"


int main(int argc, char *argv[])
{
    // 参数：程序名 原文件 输出新文件
    if (argc != 3)
    {
        fprintf(stderr, "Usage: %s source_file output_new_file\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *src_path  = argv[1];
    const char *dst_path  = argv[2];

    // 1. 打开源文件只读
    int fd_src = open(src_path, O_RDONLY);
    if (fd_src == -1)
    {
        perror("open source file failed");
        return EXIT_FAILURE;
    }

    // 获取源文件大小
    struct stat st;
    if (fstat(fd_src, &st) == -1)
    {
        perror("fstat");
        close(fd_src);
        return EXIT_FAILURE;
    }
    off_t src_file_size = st.st_size;

    // 2. 分配数组存放全部文件数据
    unsigned char *file_buf = NULL;
    if (src_file_size > 0)
    {
        file_buf = malloc(src_file_size);
        if (!file_buf)
        {
            perror("malloc fail");
            close(fd_src);
            return EXIT_FAILURE;
        }
        // 读取全部内容到数组
        ssize_t rd = read(fd_src, file_buf, src_file_size);
        if (rd != src_file_size)
        {
            perror("read source file");
            free(file_buf);
            close(fd_src);
            return EXIT_FAILURE;
        }
        printf("Read source file success, size: %lld bytes\n", (long long)src_file_size);
    }
    close(fd_src);

    // 3. 创建输出文件（不存在创建，存在清空重写）
    int fd_dst = open(dst_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd_dst == -1)
    {
        perror("open output file failed");
        if (file_buf) free(file_buf);
        return EXIT_FAILURE;
    }

    // 把数组里的原文件数据写入新文件
    if (src_file_size > 0)
    {
        ssize_t wr1 = write(fd_dst, file_buf, src_file_size);
        if (wr1 != src_file_size)
        {
            perror("write original data to new file");
            close(fd_dst);
            if (file_buf) free(file_buf);
            return EXIT_FAILURE;
        }
    }
    
    MD5_CTX ctx;
    uint8_t md5[MD5_CHECKSUM_LEN];

    MD5_Init(&ctx);
    MD5_Update(&ctx, (uint8_t *)file_buf, src_file_size);
    MD5_Final(md5, &ctx);


    #define FILE_END_LEN 20
    uint8_t buf_end[FILE_END_LEN];
    // 打印（十六进制）
    for (int i = 0; i < MD5_CHECKSUM_LEN; i++) {
        buf_end[i] = md5[i];
        printf("%02X", md5[i]);
    }
    printf("\r\n");
    for(int i=MD5_CHECKSUM_LEN; i<FILE_END_LEN; i++) {
        buf_end[i] = (uint8_t)i;
    }

    // 追加16字节0xFF到新文件末尾
    ssize_t wr2 = write(fd_dst, buf_end, FILE_END_LEN);
    if (wr2 != FILE_END_LEN) {
        perror("write MD5 bytes");
        close(fd_dst);
        if (file_buf) free(file_buf);
        return EXIT_FAILURE;
    }

    printf("Done! New file generated, added 16 bytes 0xFF at end.\n");

    // 释放资源
    close(fd_dst);
    if (file_buf) free(file_buf);
    return 0;
}