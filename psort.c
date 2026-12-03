// B2 Параллельная сортировка - процессы psort N M


#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>

int compare(const void *p1, const void *p2){    //функция для qsort
	if (*(int *)p1 > *(int *)p2) return 1;
	if (*(int *)p1 < *(int *)p2) return -1;
	return 0;

}


void check(int* orig, int* res, int m){
	int copy[m];
	memcpy(copy, orig, m*sizeof(int));

	qsort(copy, m, sizeof(int), compare);   //отсортированная копия массива

	int sum_orig = 0;
	int sum_res = 0;

	for (int i=0; i<m; i++){
		if (i>0 && res[i-1] > res[i]){    //массив отсортирован
			printf("массив не отсортирован\n");
			return;
		}   
		if (res[i] != copy[i]){     //поэлементное сравнение с правильным массивом
			printf("элементы не совпадают\n");
			return;
		}

		sum_orig += orig[i];
		sum_res += res[i];
	}

	if (sum_orig != sum_res){  //сумма совпадает с оригиналом
		printf("не совпала сумма\n");
		return;
	}
	printf("все правильно\n");
	return;


}



int main(int argc, char* argv[]){
	if (argc < 3){
		perror("psort n m");
		return 1;
	}

	int n = atoi(argv[1]);
	int m = atoi(argv[2]);
	
	//сгенерировать массив размера м из случайных чисел в диапазоне О...м
	int sort[m];

	srand(time(0));
	for (int i=0; i<m; i++){
		int rannum = rand() % (m+1);
		sort[i] = rannum;
		
	}

	//создать n дочерних процессов
	int fds_read[n];                //массив с дескрипторами на чтение каждого ребенка
	for (int i=0; i<n; i++){
		int fds[2];
		int p = pipe(fds);
		if (p == -1){
			perror("pipe");
			return 1;
		}

		int f = fork();
		if (f == -1){
			perror("fork");
			return 1;
		}
		if (f == 0){    //дочерний процесс
			close(fds[0]);
			
			for (int j=0; j<i; j++){
				close(fds_read[j]);
			}	
			
			int count = m/n;
			if ((count * n < m) && (i == n-1)) {
				count = m - (n-1)*count;  //если вдруг останутся элементы которые не влезут
			}
			int buf[count];
			for (int x=0; x<count; x++){
				buf[x] = sort[i*(m/n) + x];
			}
			qsort(buf, count, sizeof(int), compare);
			
			//отправляет родителю через пайп
			int all = count *sizeof(int);
		       	int wr = 0;
			while (wr < all){
				int w = write(fds[1], (int*)buf + wr, all - wr);
				if (w <= 0) break;
				wr += w;
			}
			close(fds[1]);
				
			exit(0);
		}
		close(fds[1]);
		fds_read[i] = fds[0];

	}
	//сортировка в родителе (слияние)
	int result[m];                         //итоговый массив
	
	int mins[n];                           //самые маленькие элементы каждого массива (первые)
	int flag_data[n];                      // 1 если остались данные в пайпе, 0 если нет

	for (int i=0; i<n; i++){
		int rd = 0;
		while (rd <sizeof(int)){
			int r = read(fds_read[i], &mins[i] + rd, sizeof(int)-rd);
			if (r <= 0) break;
			
			rd += r;
		}
		if (rd == sizeof(int)) {
			flag_data[i] = 1;
		} else{
			flag_data[i] = 0;
			close(fds_read[i]);
		}
	}

	for (int k=0; k<m; k++){
		int min = -1;                        //индекс пайпа с самым маленьким элементом
		for (int i =0; i<n; i++){
			if (flag_data[i]){
				if (min == -1 || mins[i] < mins[min]){
					min = i;
				}
			}
		}
		result[k] = mins[min];
		int rd = 0;
		while (rd < sizeof(int)){
			int r = read(fds_read[min], &mins[min] + rd, sizeof(int) - rd); //читаем из пайпа с индексом min
			if (r <= 0) break;
			rd += r;
		}
		if (rd != sizeof(int)){
			flag_data[min] = 0;
			close(fds_read[min]);
		}
	}



	
	for (int i=0; i <n; i++){
		wait(0);
	}
	
	
	check(sort, result, m);  //проверка по трем правилам

	return 0;
}

