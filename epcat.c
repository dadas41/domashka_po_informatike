#include <stdio.h>
#include <sys/epoll.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <errno.h>
#include <unistd.h>
#include <stdint.h>

#define N 5

void work(int fdinput, int fdoutput){
	char buf[1024];
	int n;
	while ((n = read(fdinput, buf, sizeof(buf))) > 0){
		int wr = 0;
		while (wr < n){ //если вдруг по каким то причинам мы пишем меньше чем читаем
			int w = write(fdoutput, &buf[wr], n - wr);
			if ( w == -1) {
				perror("write");
				return;
			}
			wr += w;
		}
	}

	if (n == -1){
		perror("read");
		return;
	}




}

int main(int argc, char* argv[]){
	int in_file = open(argv[1], O_RDONLY);
	if (in_file == -1){
		perror(argv[1]);
		return 1;
	}
	int out_file = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (out_file == -1){
		perror(argv[2]);
		close(in_file);
		return 1;
	}


	int epfd = epoll_create(1);  //создание epoll 'rptvgkzhf
	if (epfd == -1){
		perror("epoll_create");
		return 1;
	}
	
	int last_worker = -1; //выход предыдущего ребенка

	for (int i = 0; i< N; i++){
		int fds_to[2];
		if (pipe(fds_to) == -1){
			perror("pipeto");
			return 1;
		}

		int fds_from[2];
		if (i < N-1  && pipe(fds_from) == -1){
			perror("pipefrom");
			return 1;
		}
		
		int max_fd;
		if (i < N-1){
			max_fd = fds_from[1];
		} else {
			max_fd = fds_to[1];
		}

		int p = fork();
		if (p == -1){
			perror("fork");
			return 1;
		}

		if (p == 0) {
			int input = fds_to[0];
			int output;
			if (i <N-1){
				output = fds_from[1];
			} else{
				output = out_file;
			}

			for (int fd = 3; fd <= max_fd; fd++){
				if (fd != input && fd != output){
					close(fd);
				}
			}

			work(input, output);

			close(input);
			close(output);

			exit(0);
		} 

		close(fds_to[0]);

		struct epoll_event ev; //регистрация событий и настройка
		if (i == 0){ //для самого первого ребенка
			ev.events = EPOLLOUT;  //просим разбудить при начале записи
			ev.data.u64 = ((uint64_t)in_file << 32) | (uint32_t)fds_to[1]; //упаковываем два 32б дескриптора в одно 64б поле
			if (epoll_ctl(epfd, EPOLL_CTL_ADD, fds_to[1], &ev) == -1){ //наблюдение за дескриптором fds_to
				perror("epoll_ctl");
				return 1;
			}

		} else {  //для остальных детей
			ev.events = EPOLLIN;  //просим разбудить когда от прошлого ребенка поступят данные
			ev.data.u64 = ((uint64_t) last_worker << 32) | (uint32_t)fds_to[1]; //упаковываем пару
			if (epoll_ctl(epfd, EPOLL_CTL_ADD, last_worker, &ev) == -1){ //ставим выходную трубу прошлого ребенка на прослушку
				perror("epoll_ctl");
				return 1;
			}
		}
		if (i< N-1){
			close(fds_from[1]);
			last_worker = fds_from[0];
		}
		
	}

	close(out_file);

	struct epoll_event ev[64];
	int active = N;
	char buf[1024];

	while (active > 0){
		int ready = epoll_wait(epfd, ev, 64, -1);  //ждем пока хотя бы один из отслеж каналов не станет готов к чтению или записи
		if (ready == -1){
			if (errno == EINTR) continue;
			perror("epoll_wait");
			break;
		}

		for (int k=0; k<ready; k++){
			int src = (int)(ev[k].data.u64 >> 32);   //распаковываем обратно пару дескрипторов
			int dst = (int)(uint32_t)ev[k].data.u64;

			int n = read(src, buf, sizeof(buf));
			if (n > 0){
				int wr = 0;
				while (wr < n){
					int w = write(dst, &buf[wr], n-wr);
					if (w == -1){
						perror("rite");
						break;
					}
					wr += w;
				}
			} else{
				if (n == -1) perror("read");

				int saw;
				if (ev[k].events & EPOLLOUT){
					saw = dst;
				} else{
					saw = src;
				}
				epoll_ctl(epfd, EPOLL_CTL_DEL, saw, NULL);   //удаляем отработавший дескриптор из таблицы

				close(src);
				close(dst);
				active--;
			}
		}
	}

	close(epfd);

	for (int i = 0; i<N; i++){
		wait(0);
	}

	

	return 0;
}
