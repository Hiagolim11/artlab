package io.github.hiagolim11.artlab;

import android.app.Activity;
import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;

import androidx.core.content.FileProvider;

import java.io.File;

// "Compartilhar…" do ArtLab: entrega um arquivo da pasta de cache share/ a outro app.
public final class ShareHelper
{
    private static final String AUTHORITY = "io.github.hiagolim11.artlab.share";

    private ShareHelper() {}

    // Abre o seletor "Compartilhar" com o arquivo; false se não deu.
    public static boolean share(Context context, String path, String mime)
    {
        try {
            Uri uri = FileProvider.getUriForFile(context, AUTHORITY, new File(path));
            Intent send = new Intent(Intent.ACTION_SEND);
            send.setType(mime);
            send.putExtra(Intent.EXTRA_STREAM, uri);
            send.setClipData(ClipData.newRawUri("", uri)); // permissão de leitura e prévia no seletor
            send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            Intent chooser = Intent.createChooser(send, "Compartilhar");
            chooser.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            if (!(context instanceof Activity))
                chooser.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            context.startActivity(chooser);
            return true;
        } catch (Exception e) {
            return false;
        }
    }
}
