/*
 * Joris Pevcevičius, Informatika, 1 grupė
 * Lygiagretieji Skaičiavimai, 2 užduotis
 * 
 * 0*. Barjeras - su duomenų apsikeitimu
 * Objektas inicializuojamas "sąveikoje" dalyvaujančių gijų skaiciumi (N).
 * Pagrindinė operacija -
 *    int  waitBarier(int reikšmė).
 * Kiekviena šį metodą iškvietusi giją laukia, kol kvietėjų skaičius taps lygus N.
 * Tada visos N gijos "paleidžiamos" - metodas gražina asociatyvios operacijos (pvz. sumos)
 * su visomis "reikšmėmis" rezultatą - o barjeras reinicializuojamas, t.y., paruošiamas
 * sekančiam waitBarier() kvietiniui.
 */

public class Main {
    public static void main(String[] args) {
        System.out.println("Programa pradeda darba");
        try {
			pradeti(4);
		} catch (InterruptedException e) {
			e.printStackTrace();
            System.exit(1);
		}
        System.out.println("Programa baigia darba.");
    }

    private static void pradeti(int gijuSkaicius) throws InterruptedException {
        TestThread[] threads = new TestThread[gijuSkaicius];
        Barrier bendras = new Barrier(gijuSkaicius);
        for (int i = 0; i < gijuSkaicius; i++) {
            threads[i] = new TestThread(i+1, gijuSkaicius, bendras);
        }
        for (int i = 0; i < gijuSkaicius; i++) {
            threads[i].start();
        }
        for (int i = 0; i < gijuSkaicius; i++) {
            threads[i].join();
        }
    }
}

class TestThread extends Thread {
    Barrier bendras;
    int idx;
    int threadCnt;

    public TestThread(int idx, int threadCnt, Barrier bendras) {
        this.idx = idx;
        this.threadCnt = threadCnt;
        this.bendras = bendras;
    }

    public void run() {
        System.out.println("Gija " + idx + " paleista");
        try {
			threadMain();
		} catch (InterruptedException e) {
			e.printStackTrace();
            System.exit(1);
		}
        System.out.println("Gija " + idx + " baigia darba");
    }

    private void threadMain() throws InterruptedException {
        for (int i = 0; i < 25; i++) {
            int laukiamSu = i + idx;
            int tiketasiReiksme = i*threadCnt + threadCnt*(threadCnt+1)/2;
            int barjeroReiksme = bendras.waitBarrier(laukiamSu);
            if (barjeroReiksme != tiketasiReiksme) {
                System.out.println("Gija " + idx + ": gavo neteisingą reikšmę (tikėtasi " + tiketasiReiksme + ", gauta " + barjeroReiksme + ")");
                System.exit(1);
            }
        }
    }
}

class Barrier {
    int n;
    int currentCount = 0;
    int sum = 0;
    boolean cleanup = false;

    public Barrier(int n) {
        this.n = n;
    }

    int waitBarrier(int reiksme) throws InterruptedException {
        while (cleanup) {
            wait();
        }
        sum += reiksme;
        currentCount++;
        if (currentCount < n) {
            // pirmas n-1 gijų užmigdome
            wait();
        } else {
            // paskutinė n-toji gija užmigdo ateinančius waitBarrier kvietimus
            // iki kol reinicializacija bus baigta ir pažadina pirmas n-1 gijas
            cleanup = true;
            notifyAll();
        }
        // darome lokalią sumos kopiją kiekvienoje gijoje
        int retval = sum;
        currentCount--;
        if (currentCount > 0) {
            // laukiama iki kol visos gijos pasidarys lokalią sumos kopiją
            wait();
        } else {
            // paskutinė gija pasidarė kopiją - paleidžiame visas gijas ir "atšaldome"
            // naujus waitBarrier kvietimus 
            sum = 0;
            cleanup = false;
            notifyAll();
        }
        // grąžiname kopiją
        return retval;
    }
}
